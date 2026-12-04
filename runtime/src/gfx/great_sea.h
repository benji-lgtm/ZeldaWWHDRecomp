// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer: an optional stylized treatment of the finished 3D scene, shared by Metal and Vulkan
// (docs/great-sea-renderer/spec.md).
//
// Where it runs: at the first HUD layout drawn on the TV picture (OP_FRAMEGEN_LAYOUT, the point where
// "60 fps (generated)" copies the scene aside) the 3D scene and the game's own post effects (bloom,
// depth of field, its occlusion) are finished and nothing of the HUD is drawn yet. One full-screen pass
// reads a copy of that picture and the scene's depth and writes the treated picture back into the same
// target; the HUD, menus and text are drawn on top afterwards, so they never pass through it.
//
// This header is the backend-independent part: modes, presets, the scene profiles and their blending,
// the colour math (mirrored by the shader and checked on the host by runtime/tools/great_sea_test.cpp),
// the uniform block, and the shader body both backends compile (GLSL / MSL from one source).
// Every artistic constant lives here, in the profile table or the named constants below.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "great_sea_contact.h"
#include "great_sea_sky.h"
#include "great_sea_sea.h"

struct Cpu;
namespace great_sea {

// ---------------------------------------------------------------- modes, presets, controls
// Vanilla: the pass is off and the GX2 command streams are the ones without the feature.
// Enhanced: the pass is off; choosing it in the Settings window sets the port's existing enhancements to
// their recommended values (16x anisotropic filtering, occlusion centre + noise fix, full-size torchlight).
// GreatSea: Enhanced plus this pass.
enum class Mode : int { Vanilla = 0, Enhanced = 1, GreatSea = 2 };
constexpr int kModeCount = 3;
enum class Preset : int { Performance = 0, Balanced = 1, Cinematic = 2, Custom = 3 };
constexpr int kPresetCount = 4;

// the player's controls (Settings > Graphics > Great Sea Renderer); 1 = the profile as authored
struct Controls {
    float atmosphere = 1.0f;  // 0..2: distance haze and its height falloff
    float ocean = 1.0f;       // 0..2: the sea's horizon response
    float grade = 1.0f;       // 0..1: how much of the scene profile's grade is applied
    float bloom = 1.0f;       // 0.5..1.5: multiplies the profile's bloom scale (with the Bloom strength slider)
    float characters = 1.0f;  // 0..2: light on characters and props, in their own shaders (great_sea_lighting.h)
    float shadows = 1.0f;     // 0..2: contact shadows and creases (great_sea_contact.h), sun shadow edge (great_sea_shadows.h)
};
constexpr float kAtmosphereMax = 2.0f, kOceanMax = 2.0f, kGradeMax = 1.0f, kBloomMin = 0.5f, kBloomMax = 1.5f,
                kCharactersMax = 2.0f, kShadowsMax = 2.0f;

inline Controls clamp(Controls c) {
    auto fix = [](float v, float lo, float hi, float def) { return std::isfinite(v) ? std::clamp(v, lo, hi) : def; };
    c.atmosphere = fix(c.atmosphere, 0.0f, kAtmosphereMax, 1.0f);
    c.ocean = fix(c.ocean, 0.0f, kOceanMax, 1.0f);
    c.grade = fix(c.grade, 0.0f, kGradeMax, 1.0f);
    c.bloom = fix(c.bloom, kBloomMin, kBloomMax, 1.0f);
    c.characters = fix(c.characters, 0.0f, kCharactersMax, 1.0f);
    c.shadows = fix(c.shadows, 0.0f, kShadowsMax, 1.0f);
    return c;
}

// deterministic preset values (Custom: whatever the player set)
inline Controls preset_controls(Preset p) {
    switch (p) {
    case Preset::Performance: return {0.75f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f};   // no sea response, no contact taps: the cheapest path
    case Preset::Cinematic: return {1.3f, 1.3f, 1.0f, 1.1f, 1.4f, 1.3f};
    case Preset::Balanced:
    default: return {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    }
}
// the preset these controls are (Custom when they match none): the Settings window shows Custom after a slider moved
inline Preset match_preset(const Controls& c) {
    for (int i = 0; i < kPresetCount - 1; i++) {
        const Controls p = preset_controls(Preset(i));
        auto same = [](float a, float b) { return std::fabs(a - b) < 0.005f; };
        if (same(c.atmosphere, p.atmosphere) && same(c.ocean, p.ocean) && same(c.grade, p.grade) && same(c.bloom, p.bloom) &&
            same(c.characters, p.characters) && same(c.shadows, p.shadows))
            return Preset(i);
    }
    return Preset::Custom;
}

inline const char* mode_name(Mode m) {
    return m == Mode::GreatSea ? "Great Sea" : m == Mode::Enhanced ? "Enhanced" : "Vanilla";
}
inline const char* mode_key(Mode m) { return m == Mode::GreatSea ? "greatsea" : m == Mode::Enhanced ? "enhanced" : "vanilla"; }
inline const char* preset_name(Preset p) {
    static const char* const n[] = {"Performance", "Balanced", "Cinematic", "Custom"};
    return n[std::clamp(int(p), 0, kPresetCount - 1)];
}
inline bool parse_mode(const char* s, Mode& out) {
    if (!s || !*s) return false;
    auto eq = [](const char* a, const char* b) {
        for (; *a && *b; a++, b++)
            if ((*a | 0x20) != (*b | 0x20)) return false;
        return !*a && !*b;
    };
    if (eq(s, "0") || eq(s, "vanilla") || eq(s, "off")) { out = Mode::Vanilla; return true; }
    if (eq(s, "1") || eq(s, "enhanced")) { out = Mode::Enhanced; return true; }
    if (eq(s, "2") || eq(s, "greatsea") || eq(s, "great_sea") || eq(s, "on")) { out = Mode::GreatSea; return true; }
    return false;
}

// ---------------------------------------------------------------- debug views (developer tools, never saved)
enum class Debug : int {
    Off = 0,
    Split,       // left half as the game drew it, right half treated
    Distance,    // reconstructed view distance, grey (dark = near)
    Atmosphere,  // how much haze each pixel received (0 black .. max white)
    Classes,     // the pass's own classification, colour-vision-safe palette (see docs/great-sea-renderer/visual-style.md)
    Highlights,  // where the highlight shoulder compresses (orange), the bloom-relevant range
    Exposure,    // crushed blacks (blue) and clipped channels (vermillion) over grey luminance
    GradeOnly,   // the grade without the atmosphere and sea response
    Materials,   // world materials: grass green, wood brown, sand yellow, stone grey (great_sea_material.h)
    Count
};
inline const char* debug_name(Debug d) {
    static const char* const n[] = {"Off", "Before / after split", "Distance", "Atmosphere amount", "Classification",
                                    "Highlight shoulder", "Exposure check", "Grade only", "Materials"};
    return n[std::clamp(int(d), 0, int(Debug::Count) - 1)];
}

// ---------------------------------------------------------------- scene profiles
// Outdoor frames (the sky was drawn) blend Day, Sunset and Night by the game's own daylight and warmth
// (sky_frame.h) and lean towards Storm with the game's cloud strength; frames without a sky are Interior,
// or Dungeon when the stage name says so (classify_stage).
enum class ProfileId : int { Day = 0, Sunset, Night, Interior, Dungeon, Storm, Count };
constexpr int kProfiles = int(ProfileId::Count);
inline const char* profile_name(ProfileId p) {
    static const char* const n[] = {"Day", "Sunset", "Night", "Interior", "Dungeon", "Storm"};
    return n[std::clamp(int(p), 0, kProfiles - 1)];
}
inline bool parse_profile(const char* s, ProfileId& out) {
    if (!s) return false;
    for (int i = 0; i < kProfiles; i++) {
        const char* n = profile_name(ProfileId(i));
        size_t k = 0;
        while (n[k] && s[k] && (n[k] | 0x20) == (s[k] | 0x20)) k++;
        if (!n[k] && !s[k]) { out = ProfileId(i); return true; }
    }
    return false;
}

// Colours are linear light (Rec.709 primaries). Distances are game units (Link is about 100 tall, the
// sea is at height 0).
struct Profile {
    float haze[3];          // atmosphere colour when the game gives none (interiors), or mixed with its fog colour
    float gameFog;          // 0..1: how much of the game's own fog colour (outdoors) replaces `haze`
    float density;          // haze per unit of distance beyond `start` (1 - exp(-(d - start) * density))
    float start;            // haze-free distance around the camera
    float heightFalloff;    // haze thins with height above the sea: exp(-height * heightFalloff)
    float maxOpacity;       // the most haze any pixel gets: far islands keep their silhouettes
    float exposureEv;       // authored exposure (no automatic exposure)
    float contrast;         // around mid grey, in log space; protected near black
    float saturation;       // 1 = as drawn; skin hues are protected
    float shadowTint[3];    // split toning: multiplier for dark tones (cool)
    float highlightTint[3]; // ... and for light tones (warm)
    float bloom;            // multiplies the game's bloom intensity
    float ocean;            // the sea's horizon lift
};

// The authored table (art direction: docs/great-sea-renderer/visual-style.md). Day is bold on purpose (the
// target is open-world aerial light: deep, sunlit air and a soft glow); the others stay close to the game.
inline const Profile& profile(ProfileId id) {
    static const Profile table[kProfiles] = {
        // Day: luminous air (pale, sunlit distance that builds early), cool shade / warm sun, a soft glow
        {{0.40f, 0.61f, 0.83f}, 0.6f, 1.0f / 13000.0f, 500.0f, 1.0f / 6000.0f, 0.42f, 0.05f, 1.05f, 1.12f,
         {0.96f, 0.99f, 1.04f}, {1.10f, 1.03f, 0.90f}, 1.3f, 0.7f},
        // Sunset: warm amber distance, a strong temperature split (gold light, violet shade); the game's own
        // dusk is already warm, so the light tint and saturation stay modest (greens must not turn lime)
        {{0.87f, 0.40f, 0.22f}, 0.7f, 1.0f / 16000.0f, 600.0f, 1.0f / 4000.0f, 0.40f, 0.0f, 1.08f, 1.05f,
         {0.90f, 0.92f, 1.12f}, {1.10f, 1.00f, 0.88f}, 1.0f, 0.7f},
        // Night: deep blue distance and shade, a touch of exposure so faces stay readable, warm lamps; the
        // game's night is already blue-teal, so the shade tint only leans (sand and grass keep their hue)
        {{0.021f, 0.038f, 0.11f}, 0.7f, 1.0f / 15000.0f, 500.0f, 1.0f / 3000.0f, 0.40f, 0.10f, 1.02f, 0.95f,
         {0.90f, 0.96f, 1.10f}, {1.02f, 0.98f, 0.92f}, 1.1f, 0.4f},
        // Interior: almost no haze (rooms are small; a dark haze dims bright halls), slightly lifted and warm
        {{0.045f, 0.026f, 0.017f}, 0.0f, 1.0f / 12000.0f, 800.0f, 0.0f, 0.08f, 0.08f, 1.04f, 1.04f,
         {0.96f, 0.98f, 1.05f}, {1.06f, 1.01f, 0.94f}, 1.0f, 0.0f},
        // Dungeon: a light, near-neutral depth (each dungeon has its own fog: teal, amber, green; under the
        // game's sky its fog colour is taken), a slight cool shade, warm torchlight
        {{0.030f, 0.032f, 0.040f}, 0.7f, 1.0f / 8000.0f, 600.0f, 0.0f, 0.15f, 0.05f, 1.05f, 1.0f,
         {0.96f, 0.98f, 1.04f}, {1.06f, 1.00f, 0.92f}, 1.05f, 0.0f},
        // Storm: grey-blue, more haze, a little more contrast and less saturation (the game's storm palette
        // is already dark: no further exposure cut), a stronger sea response
        {{0.155f, 0.188f, 0.242f}, 0.5f, 1.0f / 10000.0f, 400.0f, 1.0f / 3000.0f, 0.50f, 0.0f, 1.06f, 0.90f,
         {0.94f, 0.97f, 1.06f}, {1.0f, 1.0f, 1.0f}, 0.9f, 0.9f},
    };
    return table[std::clamp(int(id), 0, kProfiles - 1)];
}

struct Weights {
    float w[kProfiles] = {};
};
// the blend of every profile by its weight (weights need not sum to 1: they are normalised)
inline Profile blend(const Weights& wt) {
    Profile out{};
    float sum = 0;
    for (int i = 0; i < kProfiles; i++) sum += std::max(wt.w[i], 0.0f);
    if (!(sum > 0)) return profile(ProfileId::Day);
    auto add = [](float* dst, const float* src, int n, float k) {
        for (int j = 0; j < n; j++) dst[j] += src[j] * k;
    };
    for (int i = 0; i < kProfiles; i++) {
        const float k = std::max(wt.w[i], 0.0f) / sum;
        if (k <= 0) continue;
        const Profile& p = profile(ProfileId(i));
        add(out.haze, p.haze, 3, k);
        add(out.shadowTint, p.shadowTint, 3, k);
        add(out.highlightTint, p.highlightTint, 3, k);
        out.gameFog += p.gameFog * k;
        out.density += p.density * k;
        out.start += p.start * k;
        out.heightFalloff += p.heightFalloff * k;
        out.maxOpacity += p.maxOpacity * k;
        out.exposureEv += p.exposureEv * k;
        out.contrast += p.contrast * k;
        out.saturation += p.saturation * k;
        out.bloom += p.bloom * k;
        out.ocean += p.ocean * k;
    }
    return out;
}

// Storm from the game's cloud strength (EnvLight +0xA90, cloud_proto.h Snapshot::strength): clear skies
// read below kStormStart, overcast and storms above it. Measured (docs/great-sea-renderer/status.md, "Scene
// tuning"): clear day, dusk and night read 0.000; the game's storm climbs 0 -> 0.89 -> 1.000 in a few seconds
// and rain at sea reads 1.000, so the ramp sits between the two and Storm is full on the game's plateau.
constexpr float kStormStart = 0.55f, kStormFull = 0.95f;
inline float storm_amount(float cloudStrength) {
    if (!std::isfinite(cloudStrength)) return 0.0f;
    const float t = std::clamp((cloudStrength - kStormStart) / (kStormFull - kStormStart), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
// outdoors: daylight 0..1 and warmth 0..1 (sky_frame.h SkyFrame sun[3], lit[3]), storm 0..1
inline Weights outdoor_weights(float daylight, float warmth, float storm) {
    daylight = std::clamp(std::isfinite(daylight) ? daylight : 1.0f, 0.0f, 1.0f);
    warmth = std::clamp(std::isfinite(warmth) ? warmth : 0.0f, 0.0f, 1.0f);
    storm = std::clamp(std::isfinite(storm) ? storm : 0.0f, 0.0f, 1.0f);
    Weights w;
    const float clear = 1.0f - storm;
    w.w[int(ProfileId::Night)] = (1.0f - daylight) * clear;
    w.w[int(ProfileId::Sunset)] = daylight * warmth * clear;
    w.w[int(ProfileId::Day)] = daylight * (1.0f - warmth) * clear;
    w.w[int(ProfileId::Storm)] = storm;
    return w;
}
inline Weights single(ProfileId id) {
    Weights w;
    w.w[int(id)] = 1.0f;
    return w;
}

// Stages without a sky: Dungeon for these internal stage names (prefixes), else Interior. A heuristic, kept
// here only; a stage it does not know gets the neutral-leaning Interior profile.
enum class SceneClass : int { Unknown = 0, Interior = 1, Dungeon = 2 };
inline SceneClass classify_stage(const char* name) {
    if (!name || !*name) return SceneClass::Unknown;
    static const char* const dungeon[] = {"M_NewD2", "M_Dai", "kindan", "Siren", "kaze", "Xboss", "Ganon", "GTower", "TF_",
                                          "Cave", "SubD", "M2tower", "ma2room", "ma3room", "majroom", "TyuTyu", "Hyroom", "kenroom"};
    for (const char* p : dungeon)
        if (std::strncmp(name, p, std::strlen(p)) == 0) return SceneClass::Dungeon;
    return SceneClass::Interior;
}

// A frame's target weights. Dungeons draw the game's sky box too (Dragon Roost Cavern, Forbidden Woods, the
// Forsaken Fortress tower), so the stage decides first: a dungeon is Dungeon, leaning to Storm only under a
// stormy sky; other stages are outdoors when the sky was drawn, else Interior.
inline Weights scene_weights(SceneClass sc, bool outdoors, float daylight, float warmth, float cloudStrength) {
    if (sc == SceneClass::Dungeon) {
        const float storm = outdoors ? storm_amount(cloudStrength) : 0.0f;
        Weights w;
        w.w[int(ProfileId::Dungeon)] = 1.0f - storm;
        w.w[int(ProfileId::Storm)] = storm;
        return w;
    }
    return outdoors ? outdoor_weights(daylight, warmth, storm_amount(cloudStrength)) : single(ProfileId::Interior);
}

// ---------------------------------------------------------------- smoothing
// exponential approach with time constant `tau` seconds; a step longer than `snapAfter` (a loading
// screen, a save state) jumps straight to the target
inline float approach(float current, float target, float dt, float tau, float snapAfter = 0.5f) {
    if (!std::isfinite(current) || !(dt >= 0) || dt > snapAfter || tau <= 0) return target;
    return target + (current - target) * std::exp(-dt / tau);
}
inline Weights approach(const Weights& cur, const Weights& target, float dt, float tau, float snapAfter = 0.5f) {
    Weights out;
    for (int i = 0; i < kProfiles; i++) out.w[i] = approach(cur.w[i], target.w[i], dt, tau, snapAfter);
    return out;
}
constexpr float kProfileTau = 1.2f;  // seconds: day turns to sunset and weather changes without visible steps

// ---------------------------------------------------------------- colour math (mirrored by kShaderCommon)
inline float srgb_to_linear(float c) {
    c = std::max(c, 0.0f);
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}
inline float linear_to_srgb(float c) {
    c = std::max(c, 0.0f);
    return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
}
inline float luma(const float c[3]) { return 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2]; }

// The highlight shoulder ("tone mapping" of the grade's headroom). The grade can lift a channel above
// display white by at most `headroom` H (exposure x warm tint x saturation gain); the shoulder maps [k, H]
// back onto [k, 1] with the quadratic y = k + (H - 1)(2t - t^2), t = (m - k) / (2(H - 1)), k = 2 - H,
// applied to the largest channel and scaled into the others (hue-preserving). It is C1 at the knee (slope 1),
// reaches 1 exactly at H, and is the identity when H <= 1 (nothing can clip). Values the game drew at or
// below white stay at or below white: character colours are not clipped by the treatment.
constexpr float kMidGreyH = 0.18f;  // mid grey (the contrast pivot), also kMidGrey below
inline float shoulder_knee(float headroom) { return headroom > 1.0f ? std::max(2.0f - headroom, 0.0f) : 1.0f; }
inline float shoulder(float m, float headroom) {
    if (headroom <= 1.0f) return m;  // identity (an input above 1 stays: the game's own values are not touched)
    const float k = shoulder_knee(headroom);
    if (m <= k) return m;
    const float t = std::min((m - k) / (2.0f * (headroom - 1.0f)), 1.0f);
    return k + (headroom - 1.0f) * (2.0f * t - t * t);
}
// how far above white the grade below can push a channel that the game drew at most at white: exposure and
// the warm tint scale it (luminance at most `pre`), contrast multiplies by (l / mid grey)^(contrast - 1),
// largest at l = pre (contrast >= 1, enforced in build_uniforms), and saturation moves a channel at most by
// its factor
inline float grade_headroom(float exposureMul, const float highlightTint[3], float saturation, float contrast = 1.0f) {
    const float tint = std::max({highlightTint[0], highlightTint[1], highlightTint[2], 1.0f});
    const float pre = exposureMul * tint;
    const float gain = std::pow(std::max(pre, kMidGreyH) / kMidGreyH, std::max(contrast, 1.0f) - 1.0f);
    return std::max(pre * gain * std::max(saturation, 1.0f), 1.0f);  // (at most white: no shoulder)
}

// the grade of one linear colour, as the shader does it (atmosphere aside); `out` = graded linear colour
struct Grade {
    float exposureMul = 1, contrast = 1, saturation = 1, skinProtect = 0.75f;
    float shadowTint[3] = {1, 1, 1}, highlightTint[3] = {1, 1, 1};
    float headroom = 1, intensity = 1;
};
constexpr float kMidGrey = 0.18f;
// skin-like hue (orange: red > green > blue, green between a quarter and three quarters of the way):
// 1 there, fading to 0 outside, scaled by how saturated the colour is (greys are not skin)
inline float skin_weight(const float c[3]) {
    const float mx = std::max({c[0], c[1], c[2]}), mn = std::min({c[0], c[1], c[2]});
    if (!(mx > 1e-5f) || c[0] < c[1] || c[1] < c[2]) return 0.0f;
    const float h = (c[1] - c[2]) / std::max(c[0] - c[2], 1e-5f);  // 0 red .. 1 yellow
    auto ss = [](float a, float b, float x) {
        float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
        return t * t * (3 - 2 * t);
    };
    const float hue = ss(0.08f, 0.25f, h) * (1.0f - ss(0.6f, 0.85f, h));
    const float sat = (mx - mn) / mx;
    return hue * ss(0.08f, 0.25f, sat);
}
inline void grade(const Grade& g, const float in[3], float out[3]) {
    float c[3] = {in[0] * g.exposureMul, in[1] * g.exposureMul, in[2] * g.exposureMul};
    // split toning by luminance
    {
        const float l = luma(c);
        float t = std::clamp((l - 0.02f) / (0.5f - 0.02f), 0.0f, 1.0f);
        t = t * t * (3 - 2 * t);
        for (int i = 0; i < 3; i++) c[i] *= g.shadowTint[i] + (g.highlightTint[i] - g.shadowTint[i]) * t;
    }
    // contrast around mid grey, faded out towards black (no crushed shadows)
    {
        const float l = std::max(luma(c), 1e-6f);
        float toe = std::clamp((l - 0.005f) / (0.05f - 0.005f), 0.0f, 1.0f);
        toe = toe * toe * (3 - 2 * toe);
        const float k = 1.0f + (g.contrast - 1.0f) * toe;
        const float scale = std::pow(l / kMidGrey, k - 1.0f);  // l' = kMidGrey (l / kMidGrey)^k, applied as a ratio
        for (float& v : c) v *= scale;
    }
    // saturation, less on skin
    {
        const float l = luma(c);
        const float s = g.saturation + (1.0f - g.saturation) * skin_weight(c) * g.skinProtect;
        for (float& v : c) v = std::max(l + (v - l) * s, 0.0f);
    }
    // highlight shoulder on the largest channel
    {
        const float m = std::max({c[0], c[1], c[2]});
        if (m > 1e-6f) {
            const float k = shoulder(m, g.headroom) / m;
            for (float& v : c) v *= k;
        }
    }
    for (int i = 0; i < 3; i++) out[i] = in[i] + (c[i] - in[i]) * g.intensity;
}

// ---------------------------------------------------------------- uniform block (8 x vec4 = 128 bytes, the
// minimum push-constant size): the same layout in GLSL (push constant) and MSL (setFragmentBytes)
struct Uniforms {
    float v[8][4];
};
static_assert(sizeof(Uniforms) == 128, "push-constant sized");
// v0: tanX, tanY, near, far                       (projection the scene was drawn with)
// v1: forward.y, right.y, up.y, eye.y              (world height of the camera basis and eye: height reconstruction)
// v2: haze rgb (linear), max opacity               (0: no atmosphere)
// v3: density, start, height falloff, ocean        (ocean 0: no sea response)
// v4: exposure multiplier, contrast, saturation, skin protection
// v5: shadow tint rgb, shoulder knee
// v6: highlight tint rgb, headroom
// v7: grade intensity, debug view, flags (1: depth valid, 2: the scene holds linear light), frame seed (dither)

struct Camera {
    float eye[3], center[3], up[3];
    float fovyDeg, znear, zfar, tanY;
    bool valid = false;
};

// the world-y components of the view basis (forward, right, true up): with them a pixel's world height is
// eye.y + z * (f.y + x * tanX * r.y + y * tanY * u.y), z its view depth and (x, y) its NDC
inline bool basis_heights(const Camera& cam, float out[3]) {
    float f[3] = {cam.center[0] - cam.eye[0], cam.center[1] - cam.eye[1], cam.center[2] - cam.eye[2]};
    float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (!(fl > 1e-4f)) return false;
    for (float& v : f) v /= fl;
    // r = f x up, u = r x f
    float r[3] = {f[1] * cam.up[2] - f[2] * cam.up[1], f[2] * cam.up[0] - f[0] * cam.up[2], f[0] * cam.up[1] - f[1] * cam.up[0]};
    float rl = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
    if (!(rl > 1e-4f)) return false;
    for (float& v : r) v /= rl;
    const float uy = r[2] * f[0] - r[0] * f[2];
    out[0] = f[1];
    out[1] = r[1];
    out[2] = uy;
    return std::isfinite(out[0]) && std::isfinite(out[1]) && std::isfinite(out[2]);
}

struct FrameInputs {
    Camera cam;
    float aspect = 16.0f / 9.0f;  // of the target the scene was drawn into
    bool depthValid = false;
    // the scene target holds linear light (the TV scan buffer is sRGB: the GPU encodes on the way out), else
    // display-encoded values; the treatment works in linear light either way
    bool linearInput = false;
    bool outdoors = false;        // the sky was drawn this frame
    bool tags = false;            // the scene's alpha holds material tags (great_sea.h materials)
    float gameFog[3] = {0, 0, 0}; // the game's fog colour (outdoors), display-encoded 0..1
    Controls controls;
    Debug debug = Debug::Off;
    uint32_t seed = 0;
};
inline void build_uniforms(const Profile& p, const FrameInputs& in, Uniforms& u) {
    std::memset(&u, 0, sizeof u);
    const Controls c = clamp(in.controls);
    const float tanY = in.cam.tanY > 0 ? in.cam.tanY : 0.5f;
    u.v[0][0] = tanY * (in.aspect > 0 ? in.aspect : 16.0f / 9.0f);
    u.v[0][1] = tanY;
    u.v[0][2] = in.cam.znear;
    u.v[0][3] = in.cam.zfar;
    float h[3] = {0, 0, 1};
    const bool basis = in.cam.valid && basis_heights(in.cam, h);
    u.v[1][0] = h[0], u.v[1][1] = h[1], u.v[1][2] = h[2];
    u.v[1][3] = in.cam.eye[1];
    // haze: the profile's colour, mixed with the game's own fog colour outdoors
    const float fogK = in.outdoors ? p.gameFog : 0.0f;
    for (int i = 0; i < 3; i++) u.v[2][i] = p.haze[i] + (srgb_to_linear(in.gameFog[i]) - p.haze[i]) * fogK;
    const bool depth = in.depthValid && basis && in.cam.zfar > in.cam.znear && in.cam.znear > 0;
    u.v[2][3] = depth ? std::min(p.maxOpacity * c.atmosphere, 0.75f) : 0.0f;
    u.v[3][0] = p.density * c.atmosphere;
    u.v[3][1] = p.start;
    u.v[3][2] = p.heightFalloff;
    u.v[3][3] = depth && in.outdoors ? p.ocean * c.ocean : 0.0f;
    const float exposure = std::exp2(p.exposureEv);
    u.v[4][0] = exposure;
    u.v[4][1] = std::max(p.contrast, 1.0f);  // (the shoulder's headroom bound assumes contrast >= 1)
    u.v[4][2] = p.saturation;
    u.v[4][3] = 0.75f;  // skin protection
    const float H = grade_headroom(exposure, p.highlightTint, p.saturation, u.v[4][1]);
    for (int i = 0; i < 3; i++) u.v[5][i] = p.shadowTint[i], u.v[6][i] = p.highlightTint[i];
    u.v[5][3] = shoulder_knee(H);
    u.v[6][3] = H;
    u.v[7][0] = c.grade;
    u.v[7][1] = float(int(in.debug));
    // flags: 1 depth, 2 linear input, 4 material tags; above them the characters' strength in hundredths
    // (0..200, 8 bits) and above that the shadows' strength in hundredths (great_sea_contact.h); the largest
    // value, 8 * (200 + 256 * 200), is exact in a float (the block stays 128 bytes, Vulkan's push-constant size)
    const bool tags = depth && in.tags;
    u.v[7][2] = float((depth ? 1 : 0) + (in.linearInput ? 2 : 0) + (tags ? 4 : 0) +
                      8 * (tags ? int(std::lround(c.characters * 100.0f)) + 256 * int(std::lround(c.shadows * 100.0f)) : 0));
    u.v[7][3] = float(in.seed & 0xFFFF);
}
inline Grade grade_of(const Uniforms& u) {
    Grade g;
    g.exposureMul = u.v[4][0], g.contrast = u.v[4][1], g.saturation = u.v[4][2], g.skinProtect = u.v[4][3];
    for (int i = 0; i < 3; i++) g.shadowTint[i] = u.v[5][i], g.highlightTint[i] = u.v[6][i];
    g.headroom = u.v[6][3];
    g.intensity = u.v[7][0];
    return g;
}

// TV picture test of the first-layout hook (the guest size; GamePad layouts are 854x480 family): the same
// rule as "60 fps (generated)" (gfx/vulkan/reproj.cpp layout)
inline bool is_tv_scene(uint32_t guestW, uint32_t guestH) {
    if (guestH < 360 || guestH == 480) return false;
    return std::fabs(float(guestW) * 9.0f / (float(guestH) * 16.0f) - 1.0f) <= 0.03f;
}

// ---------------------------------------------------------------- materials
// What a pixel shader of the game draws, recognised from what the translation says it reads (the same
// metadata on Metal and Vulkan), never from the game's data. Found with the shader map
// (tools/great_sea_shader_map.py) on Outset Island: the game's 3D materials read their per-draw values from
// uniform blocks only, and
//   characters and props (Link, NPCs, pots): 2 blocks, 5+ textures, the first a 2D array (its shadow maps)
//   the world (ground, grass, houses, cliffs, boats): 3 blocks, 4+ textures, the first a 2D array
//   water (the sea, its bands and surf): 3 blocks, 3+ textures, none of them the shadow array
// Everything else (HUD, sky, post effects, particles) is Other and never tagged.
enum class Material : uint8_t { Other = 0, World, Water, Actor };
struct ShaderTraits {
    int textures = 0;          // texture units read
    bool firstIsArray = false; // the lowest unit read is a 2D array
    int blocks = 0;            // uniform blocks read
    int registers = 0;         // uniform registers read (the HUD's and post effects' way)
};
inline Material classify(const ShaderTraits& t) {
    if (t.registers) return Material::Other;
    if (t.blocks == 2 && t.firstIsArray && t.textures >= 5) return Material::Actor;
    if (t.blocks == 3 && t.firstIsArray && t.textures >= 4) return Material::World;
    if (t.blocks == 3 && !t.firstIsArray && t.textures >= 3) return Material::Water;
    return Material::Other;
}
// The tag a tagged shader writes into the scene's alpha (the game leaves it 0 on 3D pixels; RGB10A2 keeps
// two bits, so the values are thirds), and the pass's reading of it.
inline float tag_alpha(Material m) { return float(int(m)) / 3.0f; }
inline Material tag_of(float alpha) { return Material(std::clamp(int(alpha * 3.0f + 0.5f), 0, 3)); }
// The translated pixel shader with the tag written: `<out>.w = <tag>;` before every `return <out>;` of its
// entry point, after the shader's own alpha test. False (source unchanged) when the colour output is missing
// or the shape is unexpected. `output` is the colour variable (MSL "out.passPixelColor0").
inline bool add_tag_write(std::string& src, const std::string& output, const std::string& ret, Material m) {
    if (src.find(output) == std::string::npos) return false;
    char value[48];
    std::snprintf(value, sizeof value, "%s.w = %.6f;\n", output.c_str(), tag_alpha(m));
    std::string out;
    size_t at = 0, n = 0;
    for (size_t r = src.find(ret); r != std::string::npos; r = src.find(ret, r + ret.size())) {
        out.append(src, at, r - at);
        out += value;
        at = r;
        n++;
    }
    if (!n) return false;
    out.append(src, at, std::string::npos);
    src.swap(out);
    return true;
}

// ---------------------------------------------------------------- the shader body
// One source for GLSL 450 and MSL: written in the common subset (vec types are #defined to float types in
// MSL; no inout, no globals, no implicit int/float mixing). gs_shade takes the display-encoded colour the
// game drew, the raw depth (GX2: 0..1, D3D-style, 1 = cleared / sky), the pixel's uv (0,0 = top left)
// and its pixel position (dither), and returns the display-encoded result.
inline const char* shader_common() {
    // the feature headers' functions first (great_sea_sky.h; great_sea_sea.h's after the helpers), then the body
    static const std::string src = std::string(sky_shader()) + R"common(
struct GS { vec4 v0; vec4 v1; vec4 v2; vec4 v3; vec4 v4; vec4 v5; vec4 v6; vec4 v7; };
float gs_lin1(float c) { c = max(c, 0.0); return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4); }
float gs_enc1(float c) { c = max(c, 0.0); return c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1.0 / 2.4) - 0.055; }
vec3 gs_lin(vec3 c) { return vec3(gs_lin1(c.x), gs_lin1(c.y), gs_lin1(c.z)); }
vec3 gs_enc(vec3 c) { return vec3(gs_enc1(c.x), gs_enc1(c.y), gs_enc1(c.z)); }
float gs_luma(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }
float gs_ss(float a, float b, float x) { float t = clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }
float gs_skin(vec3 c) {
    float mx = max(c.x, max(c.y, c.z));
    float mn = min(c.x, min(c.y, c.z));
    if (mx <= 0.00001 || c.x < c.y || c.y < c.z) return 0.0;
    float h = (c.y - c.z) / max(c.x - c.z, 0.00001);
    return gs_ss(0.08, 0.25, h) * (1.0 - gs_ss(0.6, 0.85, h)) * gs_ss(0.08, 0.25, (mx - mn) / mx);
}
float gs_shoulder(float m, float H) {
    if (H <= 1.0) return m;
    float k = max(2.0 - H, 0.0);
    if (m <= k) return m;
    float t = min((m - k) / (2.0 * (H - 1.0)), 1.0);
    return k + (H - 1.0) * (2.0 * t - t * t);
}
// the grade (great_sea.h grade()): exposure, split toning, contrast with a protected toe, saturation with
// skin protection, the highlight shoulder; returns the graded colour before the intensity mix
vec3 gs_grade(vec3 c, GS p) {
    c = c * p.v4.x;
    c = c * mix(p.v5.xyz, p.v6.xyz, gs_ss(0.02, 0.5, gs_luma(c)));
    float l = max(gs_luma(c), 0.000001);
    float k = 1.0 + (p.v4.y - 1.0) * gs_ss(0.005, 0.05, l);
    c = c * pow(l / 0.18, k - 1.0);
    l = gs_luma(c);
    float s = p.v4.z + (1.0 - p.v4.z) * gs_skin(c) * p.v4.w;
    c = max(vec3(l) + (c - vec3(l)) * s, vec3(0.0));
    float m = max(c.x, max(c.y, c.z));
    if (m > 0.000001) c = c * (gs_shoulder(m, p.v6.w) / m);
    return c;
}
float gs_hash(vec2 q) { return fract(sin(dot(q, vec2(12.9898, 78.233))) * 43758.5453); }
int gs_flags(GS p) { return int(p.v7.z + 0.5); }
bool gs_has_depth(GS p) { return (gs_flags(p) & 1) != 0; }
int gs_tag(float a) { return int(clamp(a * 3.0 + 0.5, 0.0, 3.0)); }  // 0 other, 1 world, 2 water, 3 character
float gs_viewz(float d, GS p) { return p.v0.z * p.v0.w / (p.v0.w - min(d, 0.99999) * (p.v0.w - p.v0.z)); }
)common" + sea_shader() + material_shader() + cinema_shader() + R"common(
// enc: the scene's colour; depth and alpha (the material tag) at this pixel; nTag / nDepth: the tags and depths
// one rim width to the left, right, above and below; contact: the shadows-and-contact multiplier
// (great_sea_contact.h gs_contact, 1 = none); s: sky and air (great_sea_sky.h; zeros: off), s.s2.w the
// pixel's shaft amount; seaIn, fTag, fDepth: gs_sea's inputs (great_sea_sea.h)
vec3 gs_shade(vec3 enc, float depth, vec2 uv, vec2 pixel, GS p, float alpha, vec4 nTag, vec4 nDepth, vec3 contact,
              GSSky s, GSSea seaIn, vec4 fTag, vec4 fDepth, GS_TEXP) {
    int dbg = int(p.v7.y + 0.5);
    int flags = gs_flags(p);
    bool linearIn = (flags & 2) != 0;
    bool tags = (flags & 4) != 0;
    float chars = float((flags / 8) % 256) / 100.0;
    int mat = tags ? gs_tag(alpha) : 0;
    vec3 orig = linearIn ? max(enc, vec3(0.0)) : gs_lin(enc);
    vec3 c = orig;
    // the cinematic camera's depth of field during events (great_sea_cinema.h)
    if ((flags & 1) != 0 && dbg != 7) c = gs_cinema_dof(c, depth, uv, pixel, p, seaIn, linearIn, GS_TEXA);
    if (dbg != 7) c = c * contact;  // hook: shadows & contact (great_sea_contact.h), before the haze covers it
    float haze = 0.0;
    float dist = 0.0;
    float height = 0.0;
    float sea = 0.0;
    bool sky = depth >= 0.99999;
    bool hasDepth = (flags & 1) != 0;
    // characters: a rim of light just inside the silhouette (a neighbour is farther and not the character)
    float rim = 0.0;
    if (tags && hasDepth && chars > 0.0) {
        float z = gs_viewz(depth, p);
        for (int i = 0; i < 4; i++) {
            int nm = gs_tag(nTag[i]);
            float nz = gs_viewz(nDepth[i], p);
            if (mat == 3 && nm != 3 && (nz > z * 1.08 + 20.0 || nDepth[i] >= 0.99999)) rim += 0.5;
        }
        rim = min(rim, 1.0);
    }
    if (hasDepth && !sky) {
        float n = p.v0.z;
        float f = p.v0.w;
        float z = n * f / (f - depth * (f - n));          // view depth (GX2 depth is 0..1, D3D-style)
        vec2 ndc = vec2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
        float rx = ndc.x * p.v0.x;
        float ry = ndc.y * p.v0.y;
        dist = z * sqrt(1.0 + rx * rx + ry * ry);        // distance along the ray
        float dy = p.v1.x + rx * p.v1.y + ry * p.v1.z;   // world height change per unit of view depth
        height = p.v1.w + z * dy;
        // world materials: each surface's own response to the sun (great_sea_material.h)
        if (tags && mat == 1 && dbg != 7) c = gs_material(c, p, seaIn, uv, pixel, dist, GS_TEXA);
        // atmosphere: distance haze, thinner with height above the sea, capped
        float amount = 1.0 - exp(-max(dist - p.v3.y, 0.0) * p.v3.x);
        amount = amount * exp(-max(height, 0.0) * p.v3.z);
        haze = min(amount, 1.0) * p.v2.w * (mat == 3 ? 0.3 : 1.0);  // characters keep their colours
        haze = gss_sea_haze(haze, tags, mat, height, s);  // [sky] thicker over water
        if (dbg != 7) c = mix(c, p.v2.xyz, haze);
        // the sea: the band at sea level, far enough away; a stylized Fresnel lifts it towards the horizon colour
        if (p.v3.w > 0.0 && dbg != 7) {
            float grazing = 1.0 - clamp(abs(dy) / sqrt(1.0 + rx * rx + ry * ry), 0.0, 1.0);
            sea = (1.0 - gs_ss(25.0, 60.0, abs(height))) * gs_ss(800.0, 4000.0, dist);
            if (tags) sea *= mat == 2 ? 1.0 : 0.0;  // only what the game drew as water
            float fres = grazing * grazing * grazing * grazing * grazing;
            c = mix(c, p.v2.xyz * 1.12 + c * 0.25, clamp(sea * fres * 0.35 * p.v3.w, 0.0, 0.6));
        }
        // the sea's own look (great_sea_sea.h)
        if (p.v3.w > 0.0 && dbg != 7) c = gs_sea(c, p, seaIn, mat, tags, z, dist, height, dy, rx, ry, haze, uv, pixel, nTag, nDepth, fTag, fDepth, GS_TEXA);
    }
    // the horizon glow, sky included (great_sea_sea_reflect.h)
    if (p.v3.w > 0.0 && dbg != 7) c = gs_sea_horizon(c, p, seaIn, sky, hasDepth, uv, pixel, dist, height, haze, GS_TEXA);
    // (the rim itself is drawn by the characters' own shaders on the sun's side: great_sea_lighting.h; the
    // silhouette found here only feeds the classification view)
    if (dbg != 7) c = gss_air(c, sky, p.v2.w > 0.0 ? haze / p.v2.w : 0.0, uv, p.v0, p.v1, s);  // [sky] horizon, shafts
    vec3 g = gs_grade(c, p);
    vec3 outLin = mix(c, g, p.v7.x);
    if (dbg == 1 && uv.x < 0.5) outLin = orig;
    if (dbg == 1 && abs(uv.x - 0.5) < 0.0012) outLin = vec3(1.0, 1.0, 1.0);
    if (dbg == 2) { float v = hasDepth && !sky ? clamp(log2(1.0 + dist / 100.0) / 10.0, 0.0, 1.0) : 1.0; outLin = gs_lin(vec3(v)); }
    if (dbg == 3) { float v = p.v2.w > 0.0 ? haze / p.v2.w : 0.0; outLin = gs_lin(vec3(v)); }
    if (dbg == 4) {
        // Okabe-Ito: sky blue = sky, bluish green = sea band, orange = near, yellow = middle, reddish purple = far
        vec3 k = vec3(0.337, 0.706, 0.914);
        if (!sky) k = dist < 1500.0 ? vec3(0.902, 0.624, 0.0) : dist < 15000.0 ? vec3(0.941, 0.894, 0.259) : vec3(0.8, 0.475, 0.655);
        if (!sky && sea > 0.5) k = vec3(0.0, 0.62, 0.451);
        if (!hasDepth) k = vec3(0.6, 0.6, 0.6);
        // with material tags: reddish purple = character, yellow = world, bluish green = water, white = rim
        if (tags) {
            k = mat == 3 ? vec3(0.8, 0.475, 0.655) : mat == 1 ? vec3(0.941, 0.894, 0.259) : mat == 2 ? vec3(0.0, 0.62, 0.451)
                         : vec3(0.337, 0.706, 0.914);
            if (rim > 0.0) k = vec3(1.0, 1.0, 1.0);
        }
        outLin = mix(gs_lin(k), orig, 0.35);
    }
    if (dbg == 5) {
        float m = max(c.x, max(c.y, c.z)) * p.v4.x;
        float over = clamp((m - p.v5.w) / max(p.v6.w - p.v5.w, 0.0001), 0.0, 1.0);
        outLin = mix(vec3(gs_luma(orig)), vec3(0.835, 0.369, 0.0), p.v6.w > 1.0 ? over : 0.0);
    }
    if (dbg == 6) {
        float m = max(outLin.x, max(outLin.y, outLin.z));
        float l = gs_luma(outLin);
        outLin = m >= 0.999 ? gs_lin(vec3(0.835, 0.369, 0.0)) : l <= 0.002 ? gs_lin(vec3(0.0, 0.447, 0.698)) : vec3(l);
    }
    if (dbg == 8) outLin = tags && mat == 1 ? mix(gs_material_debug(orig), orig, 0.3) : vec3(gs_luma(orig) * 0.5);
    outLin = gs_cinema_bars(outLin, uv, seaIn);  // the letterbox (great_sea_cinema.h; off unless asked for)
    vec3 o = gs_enc(outLin);
    // dither: triangular noise of one 8-bit display step, so the treated gradients (haze, sky-near tones) do not band
    float t = gs_hash(pixel + vec2(p.v7.w * 0.618, p.v7.w * 0.382)) + gs_hash(pixel.yx + vec2(17.0, 31.0) + vec2(p.v7.w, 0.0)) - 1.0;
    if (dbg == 0) o = o + vec3(t / 255.0);
    o = max(o, vec3(0.0));
    return linearIn ? gs_lin(o) : o;
}
)common";
    return src.c_str();
}

// GLSL 450 fragment shader (Vulkan): the scene copy at binding 0, the depth at binding 1, the push constant,
// and at binding 2 the sky and sea blocks (VulkanExtras: 128 bytes is all a push constant is sure to hold)
inline const char* shader_glsl_prefix() {
    return "#version 450\n"
           "layout(set=0,binding=0) uniform sampler2D sceneImg;\n"
           "layout(set=0,binding=1) uniform sampler2D depthImg;\n"
           "layout(set=0,binding=2) uniform GX { vec4 k0; vec4 k1; vec4 k2; vec4 e0; vec4 e1; vec4 e2; vec4 e3; vec4 e4; vec4 e5;"
           " vec4 e6; vec4 e7; vec4 e8; vec4 e9; vec4 e10; vec4 e11; vec4 e12; } gx;\n"
           "layout(location=0) out vec4 result;\n"
           "layout(push_constant) uniform PC { vec4 v0; vec4 v1; vec4 v2; vec4 v3; vec4 v4; vec4 v5; vec4 v6; vec4 v7; } pc;\n"
           // the scene and depth from shared code (great_sea_sea.h): globals here, so the parameter is a placeholder
           "#define GS_TEXP int gsNoTex\n#define GS_TEXA 0\n"
           "#define GS_SCENE(uv) textureLod(sceneImg, (uv), 0.0)\n#define GS_DEPTH(uv) textureLod(depthImg, (uv), 0.0).r\n";
}
inline const char* shader_glsl_main() {
    return R"glsl(
void main() {
    GS p = GS(pc.v0, pc.v1, pc.v2, pc.v3, pc.v4, pc.v5, pc.v6, pc.v7);
    ivec2 px = ivec2(gl_FragCoord.xy);
    vec2 size = vec2(textureSize(sceneImg, 0));
    vec2 uv = gl_FragCoord.xy / size;
    vec4 c = texelFetch(sceneImg, px, 0);
    float d = 1.0;
    if (gs_has_depth(p)) d = textureLod(depthImg, uv, 0.0).r;
    vec4 nTag = vec4(0.0);
    vec4 nDepth = vec4(1.0);
    bool tags = (gs_flags(p) & 4) != 0;
    if (tags) {
        int r = max(2, int(size.y / 360.0 + 0.5));  // the rim width: 2 pixels at 720p
        ivec2 lim = ivec2(size) - 1;
        ivec2 o[4] = ivec2[4](ivec2(-r, 0), ivec2(r, 0), ivec2(0, -r), ivec2(0, r));
        for (int i = 0; i < 4; i++) {
            ivec2 q = clamp(px + o[i], ivec2(0), lim);
            nTag[i] = texelFetch(sceneImg, q, 0).a;
            nDepth[i] = textureLod(depthImg, (vec2(q) + 0.5) / size, 0.0).r;
        }
    }
    // shadows & contact (great_sea_contact.h): four symmetric pairs of depth taps on world pixels,
    // their tags only where a pair is in a crease
    vec3 contact = vec3(1.0);
    float cr = gs_contact_radius(p, d, c.a, size.y);
    if (cr > 0.0) {
        vec4 dA = vec4(1.0), dB = vec4(1.0);
        ivec2 lim = ivec2(size) - 1;
        for (int i = 0; i < 4; i++) {
            ivec2 o = ivec2(round(gs_contact_dir(i) * cr));
            dA[i] = textureLod(depthImg, (vec2(clamp(px + o, ivec2(0), lim)) + 0.5) / size, 0.0).r;
            dB[i] = textureLod(depthImg, (vec2(clamp(px - o, ivec2(0), lim)) + 0.5) / size, 0.0).r;
        }
        vec4 k = gs_crease(p, d, dA, dB);
        if (dot(k, vec4(1.0)) > 0.0) {
            vec4 tA, tB;
            for (int i = 0; i < 4; i++) {
                ivec2 o = ivec2(round(gs_contact_dir(i) * cr));
                tA[i] = texelFetch(sceneImg, clamp(px + o, ivec2(0), lim), 0).a;
                tB[i] = texelFetch(sceneImg, clamp(px - o, ivec2(0), lim), 0).a;
            }
            contact = gs_contact(p, d, k, tA, tB);
        }
    }
    // [sky] sun shafts: open-sky taps towards the sun (great_sea_sky.h), as the Metal main
    GSSky s = GSSky(gx.k0, gx.k1, gx.k2);
    s.s2.w = 0.0;
    float aspect = size.x / size.y;
    if (s.s0.z > 0.0 && gs_has_depth(p) && gss_falloff(uv, s, aspect) > 0.004) {
        float j = gss_jitter(gl_FragCoord.xy);
        float sum = 0.0;
        for (int i = 0; i < 12; i++) {
            vec2 q = clamp(gss_tap(uv, s, i, j), vec2(0.0), vec2(1.0));
            if (textureLod(depthImg, q, 0.0).r < 0.99999) continue;  // geometry blocks the light
            vec3 e = texelFetch(sceneImg, min(ivec2(q * size), ivec2(size) - 1), 0).rgb;
            sum += gss_light((gs_flags(p) & 2) != 0 ? sqrt(max(e, vec3(0.0))) : e, q, s, aspect);  // (sqrt: about display-encoded)
        }
        s.s2.w = gss_shafts(sum, uv, s, aspect);
    }
    GSSea sea = GSSea(gx.e0, gx.e1, gx.e2, gx.e3, gx.e4, gx.e5, gx.e6, gx.e7, gx.e8, gx.e9, gx.e10, gx.e11, gx.e12);  // the sea block (great_sea_sea.h)
    vec4 fTag = vec4(0.0);
    vec4 fDepth = vec4(1.0);
    if (tags && p.v3.w > 0.0 && gs_tag(c.a) == 2) {  // foam: four diagonal neighbours of open water
        int r = max(4, int(size.y / 144.0 + 0.5));
        ivec2 lim = ivec2(size) - 1;
        ivec2 o[4] = ivec2[4](ivec2(-r, -r), ivec2(r, -r), ivec2(-r, r), ivec2(r, r));
        for (int i = 0; i < 4; i++) {
            ivec2 q = clamp(px + o[i], ivec2(0), lim);
            fTag[i] = texelFetch(sceneImg, q, 0).a;
            fDepth[i] = textureLod(depthImg, (vec2(q) + 0.5) / size, 0.0).r;
        }
    }
    result = vec4(gs_shade(c.rgb, d, uv, gl_FragCoord.xy, p, c.a, nTag, nDepth, contact, s, sea, fTag, fDepth, GS_TEXA), tags ? 0.0 : c.a);
}
)glsl";
}
// MSL (Metal): vertex gs_vs (full-screen triangle), fragment gs_fs
inline const char* shader_msl_prefix() {
    return "#include <metal_stdlib>\nusing namespace metal;\n#define vec2 float2\n#define vec3 float3\n#define vec4 float4\n"
           // the scene and depth from shared code (great_sea_sea.h): the main's textures, passed down
           "constexpr sampler gsNearest(filter::nearest, address::clamp_to_edge);\n"
           "#define GS_TEXP texture2d<float> gsSceneTex, depth2d<float> gsDepthTex\n#define GS_TEXA gsSceneTex, gsDepthTex\n"
           "#define GS_SCENE(uv) gsSceneTex.sample(gsNearest, (uv))\n#define GS_DEPTH(uv) gsDepthTex.sample(gsNearest, (uv))\n";
}
inline const char* shader_msl_main() {
    return R"msl(
struct GsVOut { float4 pos [[position]]; };
vertex GsVOut gs_vs(uint vid [[vertex_id]]) {
    float2 q = float2(float((vid << 1) & 2), float(vid & 2));
    GsVOut o;
    o.pos = float4(q * 2.0 - 1.0, 0.0, 1.0);
    return o;
}
fragment float4 gs_fs(GsVOut in [[stage_in]], constant GS& p [[buffer(0)]], constant GSSky& sky [[buffer(1)]],
                      constant GSSea& sea [[buffer(2)]],
                      texture2d<float> scene [[texture(0)]], depth2d<float> depth [[texture(1)]]) {
    uint2 px = uint2(in.pos.xy);
    float2 size = float2(scene.get_width(), scene.get_height());
    float2 uv = in.pos.xy / size;
    float4 c = scene.read(px);
    float d = 1.0;
    float2 dsize = float2(depth.get_width(), depth.get_height());
    if (gs_has_depth(p)) {
        uint2 dp = uint2(uv * dsize);
        d = depth.read(min(dp, uint2(dsize) - 1));
    }
    float4 nTag = float4(0.0);
    float4 nDepth = float4(1.0);
    bool tags = (gs_flags(p) & 4) != 0;
    if (tags) {
        int r = max(2, int(size.y / 360.0 + 0.5));  // the rim width: 2 pixels at 720p
        int2 o[4] = {int2(-r, 0), int2(r, 0), int2(0, -r), int2(0, r)};
        for (int i = 0; i < 4; i++) {
            uint2 q = uint2(clamp(int2(px) + o[i], int2(0), int2(size) - 1));
            nTag[i] = scene.read(q).a;
            nDepth[i] = depth.read(min(uint2((float2(q) + 0.5) / size * dsize), uint2(dsize) - 1));
        }
    }
    // shadows & contact (great_sea_contact.h): four symmetric pairs of depth taps on world pixels,
    // their tags only where a pair is in a crease
    float3 contact = float3(1.0);
    float cr = gs_contact_radius(p, d, c.a, size.y);
    if (cr > 0.0) {
        float4 dA = float4(1.0), dB = float4(1.0);
        int2 lim = int2(size) - 1;
        for (int i = 0; i < 4; i++) {
            int2 o = int2(round(gs_contact_dir(i) * cr));
            dA[i] = depth.read(min(uint2((float2(clamp(int2(px) + o, int2(0), lim)) + 0.5) / size * dsize), uint2(dsize) - 1));
            dB[i] = depth.read(min(uint2((float2(clamp(int2(px) - o, int2(0), lim)) + 0.5) / size * dsize), uint2(dsize) - 1));
        }
        float4 k = gs_crease(p, d, dA, dB);
        if (dot(k, float4(1.0)) > 0.0) {
            float4 tA, tB;
            for (int i = 0; i < 4; i++) {
                int2 o = int2(round(gs_contact_dir(i) * cr));
                tA[i] = scene.read(uint2(clamp(int2(px) + o, int2(0), lim))).a;
                tB[i] = scene.read(uint2(clamp(int2(px) - o, int2(0), lim))).a;
            }
            contact = gs_contact(p, d, k, tA, tB);
        }
    }
    // [sky] sun shafts: open-sky taps towards the sun (great_sea_sky.h)
    GSSky s = sky;
    s.s2.w = 0.0;
    float aspect = size.x / size.y;
    if (s.s0.z > 0.0 && gs_has_depth(p) && gss_falloff(uv, s, aspect) > 0.004) {
        float j = gss_jitter(in.pos.xy);
        float sum = 0.0;
        for (int i = 0; i < 12; i++) {
            float2 q = clamp(gss_tap(uv, s, i, j), float2(0.0), float2(1.0));
            if (depth.read(min(uint2(q * dsize), uint2(dsize) - 1)) < 0.99999) continue;  // geometry blocks the light
            float3 e = scene.read(min(uint2(q * size), uint2(size) - 1)).rgb;
            sum += gss_light((gs_flags(p) & 2) != 0 ? sqrt(max(e, float3(0.0))) : e, q, s, aspect);  // (sqrt: about display-encoded)
        }
        s.s2.w = gss_shafts(sum, uv, s, aspect);
    }
    float4 fTag = float4(0.0);
    float4 fDepth = float4(1.0);
    if (tags && p.v3.w > 0.0 && gs_tag(c.a) == 2) {  // foam: four diagonal neighbours of open water
        int r = max(4, int(size.y / 144.0 + 0.5));
        int2 o[4] = {int2(-r, -r), int2(r, -r), int2(-r, r), int2(r, r)};
        for (int i = 0; i < 4; i++) {
            uint2 q = uint2(clamp(int2(px) + o[i], int2(0), int2(size) - 1));
            fTag[i] = scene.read(q).a;
            fDepth[i] = depth.read(min(uint2((float2(q) + 0.5) / size * dsize), uint2(dsize) - 1));
        }
    }
    return float4(gs_shade(c.rgb, d, uv, in.pos.xy, p, c.a, nTag, nDepth, contact, s, sea, fTag, fDepth, scene, depth), tags ? 0.0 : c.a);
}
)msl";
}

// ---------------------------------------------------------------- the runtime (great_sea.cpp)
// settings, any thread. WWHD_GREAT_SEA=vanilla|enhanced|greatsea and WWHD_GREAT_SEA_PRESET=0..2 win for
// this start and are not saved; WWHD_GREAT_SEA_DEBUG=<n> (a Debug view) and
// WWHD_GREAT_SEA_PROFILE=day|sunset|night|interior|dungeon|storm (freeze the profile) are developer switches.
Mode mode();
void set_mode(Mode m);
bool mode_env_override();
Preset preset();
void set_preset(Preset p);         // Custom keeps the current controls
Controls controls();
void set_controls(const Controls& c);  // the preset becomes the one these controls match (or Custom)
Debug debug();
void set_debug(Debug d);           // never saved
int forced_profile();              // -1: automatic
void set_forced_profile(int id);   // never saved
bool scene_pass_active();          // the pass runs (Great Sea mode): the camera and layout commands are emitted
// material tags (great_sea.h materials): on while the pass runs; the scene's colour target (its guest
// address), set by the pass each frame, is the one tagged draws write their tag into
bool tags_active();
void set_scene_target(uint32_t addr);
uint32_t scene_target();
// the Settings window, when Enhanced or Great Sea is chosen: the port's existing enhancements at their
// recommended values (16x anisotropic filtering, occlusion centre + noise fix, full-size torchlight)
void apply_enhanced_defaults();
// game thread, once per drawn frame while active: the current stage's internal name (8 characters at most)
void set_stage(const char* name);
// game thread, once per drawn frame while active: the event's actors the cinematic camera keeps in focus (Cpu: for
// the actor lookup; great_sea_cinema.h)
void cinema_subjects_frame(Cpu* c);
// render thread: the camera of the frame (OP_FRAMEGEN_CAMERA payload, framegen.h) and the sky snapshot
// the game is drawing (OP_CLOUDS_BEGIN)
void on_camera(const uint32_t* words, uint32_t n);
void on_sky(uint32_t seq);
// render thread, at the first layout on a target (the backends' scene_complete): false = no pass on this
// target this frame (off, not the TV picture, already done this frame, no 3D camera); else the uniforms
bool frame_uniforms(uint64_t frame, uint32_t guestW, uint32_t guestH, uint32_t pixelW, uint32_t pixelH, bool depthValid,
                    bool linearInput, bool tagsWritten, Uniforms& out);
// the sky and air values of the frame frame_uniforms last accepted (great_sea_sky.h; Metal buffer 1)
const SkyUniforms& sky_uniforms();
// the bloom intensity factor of the current profile and controls (1 while the pass is off)
float bloom_scale();
// the blended profile for the Settings window ("Day 72%, Sunset 28%"); "" while off
void describe(char* out, size_t size);
// GPU time of the pass (WWHD_GREAT_SEA_TIME=1): the backends report each timed pass, the log averages them
void report_gpu_time(double seconds);
bool timing();

}  // namespace great_sea
