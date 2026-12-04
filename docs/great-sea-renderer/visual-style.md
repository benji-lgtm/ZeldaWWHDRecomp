# Great Sea Renderer: visual style

## Intent

Wind Waker is an illustration: flat colour regions, graphic silhouettes, cel shadows, painted skies. Great Sea
adds what a painter adds to a background plate, not what a physically based renderer adds:

- **Distance as colour.** Far things take on the colour of the air (aerial perspective), and lose a little
  contrast, so the Great Sea reads larger. Islands never disappear: haze stops at a per-profile maximum
  (about a third by day).
- **Temperature, not darkness.** Shade gets slightly cooler and light slightly warmer (split toning of a few
  percent). The picture does not get darker or greyer.
- **The sea's horizon.** At grazing angles the sea lifts toward the horizon colour, a stylized Fresnel. Near
  water keeps the game's saturated blue regions.
- **Time and weather as palettes.** Each scene profile is a small palette shift, blended smoothly.
- **Characters first.** Skin hues are protected from saturation changes, blacks are protected from contrast,
  and nothing the game drew at or below white is pushed past white.

- **Characters read first.** A rim of light just inside character silhouettes (only where the background is
  farther), so Link and the NPCs separate from busy backgrounds. Only characters and props get it. No ink
  outlines: tried, and they fought the game's own look.
- **Painted creases.** ("Shadows & contact", `great_sea_contact.h`.) Concave corners of the world (wall meets
  ground, posts, beams against walls) get a short shade band, quantised into two soft steps. The shade takes
  the sky's colour mixed with the profile's shade tint, never grey, only on world surfaces, fading out by 6000
  units. Nothing darkens on or around characters: the game draws their shadows, and a contact shade under the
  feet doubled it (tried, removed). The game's own shadow maps and its broad 960x540 occlusion stay as they
  are; this adds the small scale they cannot resolve.

## Must not

Photorealism, generic PBR, a dark or desaturated "gritty" grade, a full-screen sharpening or Sobel outline, a
veil of bloom over daylight scenes, lens dirt, film grain, anything that moves HUD or text.

## Profiles (linear light; `runtime/src/gfx/great_sea.h`)

| Profile | Haze colour | Haze start / density | Max haze | Exposure | Contrast | Saturation | Shade / light tint | Bloom | Sea |
|---|---|---|---|---|---|---|---|---|---|
| Day | pale sky blue, 60% the game's fog colour | 500 / 1/13000 | 0.42 | +0.05 EV | 1.05 | 1.12 | cool 4% / warm 10% | 1.3 | 0.7 |
| Sunset | amber, 70% game fog | 600 / 1/16000 | 0.40 | 0 EV | 1.08 | 1.05 | violet shade / gold light 10–12% | 1.0 | 0.7 |
| Night | deep blue, 70% game fog | 500 / 1/15000 | 0.40 | +0.10 EV (faces stay readable) | 1.02 | 0.95 | blue shade 10%, warm lamps | 1.1 | 0.4 |
| Interior | warm dark (rooms are small) | 800 / 1/12000 | 0.08 | +0.08 EV | 1.04 | 1.04 | slight | 1.0 | 0 |
| Dungeon | near-neutral dark, 70% game fog under a sky | 600 / 1/8000 | 0.15 | +0.05 EV | 1.05 | 1.0 | slight cool shade, warm torchlight | 1.05 | 0 |
| Storm | grey-blue, 50% game fog | 400 / 1/10000 | 0.50 | 0 EV | 1.06 | 0.90 | cool | 0.9 | 0.9 |

Haze is `maxHaze × (1 − exp(−(distance − start) × density))`, thinner with height above the sea: at the day
values a cliff 6000 units away gets about 7%, an island 30000 away about 25%, the horizon at most 32%.

Grade values move the picture by a few percent to about fifteen (sunset, night); the largest visible change is the haze on far geometry.
Changing a value means editing this one table (and this page), then checking the captures listed in
[testing.md](testing.md).

## Sky and air (`runtime/src/gfx/great_sea_sky.h`)

Bolder than the rest of the treatment on purpose (light and air are wanted, as long as characters stay
readable and noon is never washed out):

- **Sun shafts.** The sky around the game's sun (g_env_light's sun packet: the position the game draws the
  sun at) shines along the lines towards it; geometry in front of that disc (palms, roofs, islands) leaves
  dark gaps, so the light between them reads as rays, and the open sky around the sun glows. 12 jittered taps
  per pixel, screen-blended (never past white): at most 55% at golden hour, 44% by day, none at night, in
  storms, or with the sun behind the camera or more than 0.8 of a screen off it (so a sun just out of view
  still lights the air).
- **The horizon band.** About 27 degrees either side of the horizon lean towards the time of day's colour
  (pale by day 32%, amber at golden hour 55%, cool blue at night 22%), warmer towards the sun; on the sky, and
  on far things in proportion to their haze (aerial perspective lifting them towards the sky).
- **Haze over water.** Water (the material tag, else the sea-level band) takes about 0.7x the haze of land at
  the same distance, so the sea keeps its deep blue (more haze washed it out to a pale periwinkle).

All three scale with the Atmosphere slider. On Vulkan the sky and sea values travel in a small uniform buffer
(binding 2), because the 128-byte push constant is full.
`WWHD_GREAT_SEA_SUN=x,y,z` forces the sun's world direction (the saved states are daytime with the sun mostly
off-screen); the pass log line prints the sun's direction, screen position, shaft strength and the camera's
view vector to aim it.

## The ocean (`runtime/src/gfx/great_sea_sea*.h`)

One file per theme, each on open water only (the water tag), each with a strength switch
`WWHD_GREAT_SEA_<THEME>=0..2` (default 1; 0 is exactly the look before it):

| Theme (switch) | What it adds |
|---|---|
| Shore (`SHORE`) | deeper blue looking down into open water, turquoise over sand, caustic light in the shallows, broken white foam where something meets the water (within 60 units of sea level: a deck above the water gets none) |
| Reflect (`REFLECT`) | the sky's time-of-day colour in the water, the world (islands, the ship, characters at half) mirrored at grazing views with a wave wobble, a thin horizon glow (strongest at golden hour towards the sun) |
| Waves (`WAVES`) | two-step cel shading of wave faces towards / away from the sun (the mesh's slope plus a drifting world wave pattern: the game's sea is nearly flat), pale crest lines near the camera, a finer calmer octave far away |
| Glint (`GLINT`) | a brighter sun path with a few small sparkles gathered in its middle (gold at golden hour; none elsewhere: a carpet of them read as ice, big four-point stars as confetti), turquoise glow through backlit wave tops, a dim, narrow silver moon path at night with fewer sparkles |
| Wake (`WAKE`) | a foam trail and bow foam behind the boat when sailing (from the ship actor's position and heading) |
| Weather (`WEATHER`) | at storm: darker greener water, drifting cloud shadows, whitecaps; rain rings near the camera in heavy storms |
| Soft particles (`SOFT_PARTICLES`, Metal) | splashes and other blended effects fade where they touch the scene instead of cutting off at a hard line |

Everything stays cel: hard-edged steps and flecks, no normal-mapped glossy water. The strongest themes need the
sun in front of the camera (sun path, sparkles, crest glow, wave steps facing it); with the sun high behind,
the sea changes only gently. `WWHD_GREAT_SEA_SUN_AHEAD=<degrees>` previews a sun straight ahead, `WWHD_GREAT_SEA_MOON_AHEAD=<degrees>` a moon.

## Rupees (`runtime/src/gfx/great_sea_jewel.h`)

Cut jewels, not plastic: each facet one of three cel tones (deep and saturated, the stone's colour, pale where
light bends back out) so the cut reads as it turns, crisp white glints on the brightest facets, a more opaque
body. Drawn at 0.7 of the game's size, and without the sun shadow that smeared into a blocky dark halo behind
them. The Characters control sets the strength (0 = the game's rupee).

## Sun shadows (`runtime/src/gfx/great_sea_shadows.h`)

Cel shadows: one clean edge, the same every frame. The game's noisy two-tap lookup becomes a fixed 12-tap filter
and a step, and the shadow buffer's blur is steepened again; distant shadows still fade out gently. The Shadows
control sets the edge (0 = the game's soft shadow, 1 crisp, 2 crisper).

## Wind (`runtime/src/great_sea_wind.h`)

The game's own wind moves the grass: blades, flowers and small trees lean downwind (the direction the Wind Waker
sets), more in a strong wind, and gusts roll across a field as waves, bending each band of grass further as
they pass. The game's flutter stays on top. Flags, sails and palms already follow the game's wind. Game side
(the plants' animation slots), so both renderers show it; `WWHD_GREAT_SEA_WIND=0..2` (0 = the game's sway).

## Cinematic camera (`runtime/src/gfx/great_sea_cinema.h`)
- While an event runs (a cutscene, a conversation, a get-item scene: the play state's event mode) the picture
  eases over 0.6 s into a shallow depth of field. The focus sits on the farthest of the camera's centre and the
  event's actors (the talk partner and the two actors the event names), a little behind them: whoever is speaking
  stays sharp, also when the camera centres on Link and the partner is further away (a Fishman in the water).
  Only what lies behind them goes soft (3.5 px at 720 lines at full), the sky fully; the foreground stays sharp.
  A conversation whose partner cannot be found gets no blur. It eases out when the player has control again.
- A gather over a 16-tap golden-angle disc of the scene copy; a neighbour counts where its own blur reaches the
  pixel, so a sharp subject never smears over a soft background.
- Letterbox, off unless `WWHD_GREAT_SEA_LETTERBOX=1`: bars easing in to 2.39:1 during events, under the HUD.
- `WWHD_GREAT_SEA_OCEAN=0..1|split` (default 0): the realistic sea prototype instead of the cel sea on open water
  (`split`: cel left, realistic right). `great_sea_sea_ocean.h`.
- `WWHD_GREAT_SEA_CINEMA=0..2` (default 1; 0 off, 2 twice the blur); `WWHD_GREAT_SEA_CINEMA_FORCE=1` acts as if an
  event ran (captures, tuning).

## World materials (`runtime/src/gfx/great_sea_material.h`)
- The game's world light is one flat mix for every surface; Great Sea gives each kind its own response to the
  sun, judged from the surface's painted colour (world pixels only, never characters, water or effects):
  grass and leaves, wood, sand and thatch, and stone (everything else: rock, plaster, painted walls).
- Form: faces turned from the sun take a cool, sky-hued cel shade (strongest on stone, light on grass); faces
  square to the sun warm in the sun's colour (stone, sand, wood).
- Grass and leaves: light through the blades when the sun is ahead of the camera (a warm yellow-green lift, less
  with the sun overhead) and a pale sky sheen at grazing angles.
- Wood: a warm bounce in its shade instead of grey.
- Fades out by 9000 units (depth facings get coarse) and at night. `WWHD_GREAT_SEA_MATERIALS=0..2`; the debug
  view Materials shows the classes (grass green, wood brown, sand yellow, stone grey).

## Debug palette

The classification view uses the Okabe–Ito colours (readable with the common colour-vision deficiencies):
sky blue = sky, bluish green = sea band, orange = near (< 1500 units), yellow = middle (< 15000), reddish
purple = far, grey = no depth. The exposure check uses vermillion for clipped channels and blue for crushed
blacks over grey luminance.

## Scene tuning

Day was tuned on Outset Island; Sunset, Night, Storm, Interior and Dungeon on the game's own scenes (GameCube
saves converted with `tools/savegame/gc2hd.py`, the game's storm, saved clocks moved to dusk): see
[status.md](status.md) "Scene tuning". The stage picks the profile before the sky does: dungeons draw the
game's sky box too, so a dungeon stage is Dungeon (Storm under a stormy sky), never Day or Night. Still
untuned: a lit house interior with characters (no save starts in one), combat and effects.
