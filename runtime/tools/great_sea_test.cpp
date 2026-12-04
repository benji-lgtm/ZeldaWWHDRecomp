// Great Sea Renderer host-side checks (runtime/src/gfx/great_sea.h): colour conversions, the highlight
// shoulder, the grade's guarantees (no clipping of what the game drew at or below white, protected blacks
// and skin), profile blending and smoothing, presets, stage classification, uniform packing.
#include "gfx/great_sea.h"
#include "gfx/great_sea_lighting.h"
#include "gfx/great_sea_jewel.h"
#include "gfx/great_sea_shadows.h"
#include "great_sea_wind.h"
#include "gfx/great_sea_soft.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace great_sea;

static bool near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }

static void colour_conversions() {
    for (int i = 0; i <= 255; i++) {
        const float e = float(i) / 255.0f;
        assert(near(linear_to_srgb(srgb_to_linear(e)), e, 1e-5f));
    }
    assert(near(srgb_to_linear(0.0f), 0.0f) && near(srgb_to_linear(1.0f), 1.0f));
    assert(near(srgb_to_linear(0.5f), 0.21404f, 1e-4f));  // the IEC 61966-2-1 curve
    assert(srgb_to_linear(-0.1f) == 0.0f);
    // monotonic
    float prev = -1;
    for (int i = 0; i <= 1000; i++) {
        const float v = linear_to_srgb(float(i) / 1000.0f);
        assert(v >= prev);
        prev = v;
    }
}

static void shoulder_curve() {
    // identity without headroom
    for (float m : {0.0f, 0.3f, 1.0f, 1.4f}) assert(shoulder(m, 1.0f) == m);
    for (float H : {1.02f, 1.1f, 1.25f, 1.5f}) {
        const float k = shoulder_knee(H);
        assert(near(k, 2.0f - H));
        assert(near(shoulder(H, H), 1.0f, 1e-6f));  // the grade's maximum lands on white
        assert(shoulder(k * 0.5f, H) == k * 0.5f);  // below the knee: untouched
        // C1 at the knee: slope 1
        const float d = 1e-3f * (H - 1.0f);  // the slope there is 1 - t, t = d / (2(H - 1))
        assert(near((shoulder(k + d, H) - shoulder(k, H)) / d, 1.0f, 2e-3f));
        // monotonic and never above white within [0, H]
        float prev = -1;
        for (int i = 0; i <= 400; i++) {
            const float m = H * float(i) / 400.0f;
            const float y = shoulder(m, H);
            assert(y >= prev - 1e-7f && y <= 1.0f + 1e-6f);
            prev = y;
        }
    }
}

static Grade grade_for(ProfileId id, float intensity = 1.0f) {
    FrameInputs in;
    in.controls.grade = intensity;
    Uniforms u;
    build_uniforms(profile(id), in, u);
    return grade_of(u);
}

static void grade_guarantees() {
    for (int id = 0; id < kProfiles; id++) {
        const Grade g = grade_for(ProfileId(id));
        assert(g.headroom >= 1.0f);
        // nothing the game drew at or below white leaves [0, 1]: no clipped character colours
        for (int r = 0; r <= 8; r++)
            for (int gg = 0; gg <= 8; gg++)
                for (int b = 0; b <= 8; b++) {
                    const float in[3] = {r / 8.0f, gg / 8.0f, b / 8.0f};
                    float out[3];
                    grade(g, in, out);
                    for (float v : out) assert(v >= 0.0f && v <= 1.0f + 1e-5f && std::isfinite(v));
                }
        // black stays black; deep shadows are not crushed below 85% of their value
        const float black[3] = {0, 0, 0};
        float out[3];
        grade(g, black, out);
        assert(out[0] == 0 && out[1] == 0 && out[2] == 0);
        const float deep[3] = {0.004f, 0.004f, 0.004f};
        grade(g, deep, out);
        assert(luma(out) >= 0.85f * luma(deep));
    }
    // intensity 0 is the identity
    const Grade off = grade_for(ProfileId::Sunset, 0.0f);
    const float c[3] = {0.3f, 0.5f, 0.7f};
    float o[3];
    grade(off, c, o);
    assert(near(o[0], c[0], 1e-6f) && near(o[1], c[1], 1e-6f) && near(o[2], c[2], 1e-6f));
    // skin is protected: a skin tone's saturation changes less than a sky blue's under the same grade
    const Grade day = grade_for(ProfileId::Day);
    auto sat = [](const float* v) {
        const float mx = std::fmax(v[0], std::fmax(v[1], v[2])), mn = std::fmin(v[0], std::fmin(v[1], v[2]));
        return mx > 0 ? (mx - mn) / mx : 0.0f;
    };
    const float skin[3] = {srgb_to_linear(0.94f), srgb_to_linear(0.78f), srgb_to_linear(0.66f)};
    const float sky[3] = {srgb_to_linear(0.35f), srgb_to_linear(0.65f), srgb_to_linear(0.95f)};
    assert(skin_weight(skin) > 0.5f && skin_weight(sky) == 0.0f);
    // with a saturation boost, protection keeps a skin tone's saturation nearer to the original
    Grade boost = day, unprotected = day;
    boost.saturation = unprotected.saturation = 1.15f;
    unprotected.skinProtect = 0.0f;
    float gp[3], gu[3];
    grade(boost, skin, gp);
    grade(unprotected, skin, gu);
    assert(std::fabs(sat(gp) - sat(skin)) < std::fabs(sat(gu) - sat(skin)));
    // the treatment stays close to the original: mid tones move by at most a few percent of luminance
    for (int id = 0; id < kProfiles; id++) {
        const Grade g = grade_for(ProfileId(id));
        const float mid[3] = {0.2f, 0.2f, 0.2f};
        grade(g, mid, o);
        assert(std::fabs(luma(o) / luma(mid) - 1.0f) < 0.2f);
    }
}

static void profiles_and_blending() {
    // a single weight is that profile
    for (int id = 0; id < kProfiles; id++) {
        const Profile b = blend(single(ProfileId(id)));
        const Profile& p = profile(ProfileId(id));
        assert(near(b.density, p.density, 1e-9f) && near(b.maxOpacity, p.maxOpacity) && near(b.contrast, p.contrast));
        assert(p.maxOpacity <= 0.5f);  // silhouettes stay readable
        assert(p.exposureEv >= -0.25f && p.exposureEv <= 0.25f);
    }
    // weights are normalised; a half blend is the midpoint
    Weights w;
    w.w[int(ProfileId::Day)] = 2, w.w[int(ProfileId::Night)] = 2;
    const Profile mid = blend(w);
    assert(near(mid.start, 0.5f * (profile(ProfileId::Day).start + profile(ProfileId::Night).start), 1e-2f));
    // no weights: Day
    assert(near(blend(Weights{}).contrast, profile(ProfileId::Day).contrast));
    // outdoor weights
    auto sum = [](const Weights& x) {
        float s = 0;
        for (float v : x.w) s += v;
        return s;
    };
    const Weights noon = outdoor_weights(1, 0, 0);
    assert(near(noon.w[int(ProfileId::Day)], 1) && near(sum(noon), 1));
    const Weights dusk = outdoor_weights(1, 1, 0);
    assert(near(dusk.w[int(ProfileId::Sunset)], 1));
    const Weights night = outdoor_weights(0, 0, 0);
    assert(near(night.w[int(ProfileId::Night)], 1));
    const Weights storm = outdoor_weights(1, 0, 1);
    assert(near(storm.w[int(ProfileId::Storm)], 1) && near(sum(storm), 1));
    assert(near(sum(outdoor_weights(0.3f, 0.6f, 0.4f)), 1, 1e-5f));
    assert(near(sum(outdoor_weights(NAN, NAN, NAN)), 1));
    // storm calibration: clear below the start, full above the end, smooth in between
    assert(storm_amount(0.0f) == 0 && storm_amount(kStormStart) == 0 && near(storm_amount(kStormFull), 1) && storm_amount(NAN) == 0);
    assert(storm_amount(0.75f) > 0 && storm_amount(0.75f) < 1);
    // measured values (status.md "Scene tuning"): clear skies 0, the game's storm 0.89 then 1
    assert(storm_amount(0.0f) == 0 && storm_amount(0.894f) > 0.9f && storm_amount(1.0f) == 1);
    // scene weights: the stage decides first (dungeons draw the sky box too), then the sky
    const Weights dungeonSky = scene_weights(SceneClass::Dungeon, true, 1, 0, 0);
    assert(near(dungeonSky.w[int(ProfileId::Dungeon)], 1) && near(sum(dungeonSky), 1));
    const Weights dungeonStorm = scene_weights(SceneClass::Dungeon, true, 1, 0, 1);
    assert(near(dungeonStorm.w[int(ProfileId::Storm)], 1) && near(sum(dungeonStorm), 1));
    assert(near(scene_weights(SceneClass::Dungeon, false, 1, 0, 1).w[int(ProfileId::Dungeon)], 1));  // no sky, no storm
    assert(near(scene_weights(SceneClass::Interior, false, 1, 0, 1).w[int(ProfileId::Interior)], 1));
    assert(near(scene_weights(SceneClass::Interior, true, 0, 0, 0).w[int(ProfileId::Night)], 1));
    assert(near(scene_weights(SceneClass::Unknown, true, 1, 1, 0).w[int(ProfileId::Sunset)], 1));
}

static void smoothing() {
    // converges, without overshoot, and in the time constant's proportion
    float v = 0;
    for (int i = 0; i < 60; i++) v = approach(v, 1.0f, 1.0f / 60.0f, kProfileTau);
    assert(near(v, 1.0f - std::exp(-1.0f / kProfileTau), 1e-3f));
    for (int i = 0; i < 6000; i++) v = approach(v, 1.0f, 1.0f / 60.0f, kProfileTau);
    assert(v <= 1.0f && near(v, 1.0f, 1e-4f));
    // a long gap (loading) snaps; a NaN state recovers
    assert(approach(0.0f, 1.0f, 2.0f, kProfileTau) == 1.0f);
    assert(approach(NAN, 0.5f, 0.016f, kProfileTau) == 0.5f);
    // frame-rate independent: 60 steps of 1/60 s equal 30 steps of 1/30 s
    float a = 0, b = 0;
    for (int i = 0; i < 60; i++) a = approach(a, 1.0f, 1.0f / 60.0f, kProfileTau);
    for (int i = 0; i < 30; i++) b = approach(b, 1.0f, 1.0f / 30.0f, kProfileTau);
    assert(near(a, b, 1e-4f));
}

static void presets_and_modes() {
    for (int i = 0; i < kPresetCount - 1; i++) {
        const Controls c = preset_controls(Preset(i));
        assert(match_preset(c) == Preset(i));  // deterministic and recognised
        const Controls k = clamp(c);
        assert(near(k.atmosphere, c.atmosphere) && near(k.ocean, c.ocean) && near(k.grade, c.grade) && near(k.bloom, c.bloom));
    }
    Controls custom = preset_controls(Preset::Balanced);
    custom.atmosphere = 0.42f;
    assert(match_preset(custom) == Preset::Custom);
    custom = preset_controls(Preset::Balanced);
    custom.shadows = 0.3f;  // the shadows control alone makes it Custom
    assert(match_preset(custom) == Preset::Custom);
    assert(preset_controls(Preset::Performance).shadows == 0.0f);  // no contact taps in Performance
    // Performance skips the sea response
    assert(preset_controls(Preset::Performance).ocean == 0.0f);
    // clamping: out of range and NaN (a hand-edited settings file)
    Controls bad{NAN, 99.0f, -3.0f, 0.0f};
    bad = clamp(bad);
    assert(bad.atmosphere == 1.0f && bad.ocean == kOceanMax && bad.grade == 0.0f && bad.bloom == kBloomMin);
    Mode m;
    assert(parse_mode("vanilla", m) && m == Mode::Vanilla);
    assert(parse_mode("GreatSea", m) && m == Mode::GreatSea);
    assert(parse_mode("1", m) && m == Mode::Enhanced);
    assert(!parse_mode("bogus", m) && !parse_mode(nullptr, m) && !parse_mode("", m));
    ProfileId p;
    assert(parse_profile("sunset", p) && p == ProfileId::Sunset && !parse_profile("sun", p));
    // the default mode is Vanilla (a fresh or older settings file changes nothing)
    assert(int(Mode::Vanilla) == 0);
}

static void stages() {
    assert(classify_stage("M_NewD2") == SceneClass::Dungeon);
    assert(classify_stage("kindan") == SceneClass::Dungeon);
    assert(classify_stage("LinkRM") == SceneClass::Interior);
    assert(classify_stage("sea") == SceneClass::Interior);  // (only used for frames without a sky)
    assert(classify_stage("") == SceneClass::Unknown && classify_stage(nullptr) == SceneClass::Unknown);
}

static void uniforms_and_geometry() {
    // a level camera looking along +z from 500 above the sea
    FrameInputs in;
    in.cam.eye[0] = 0, in.cam.eye[1] = 500, in.cam.eye[2] = 0;
    in.cam.center[0] = 0, in.cam.center[1] = 500, in.cam.center[2] = 1000;
    in.cam.up[0] = 0, in.cam.up[1] = 1, in.cam.up[2] = 0;
    in.cam.znear = 10, in.cam.zfar = 200000, in.cam.tanY = 0.5f, in.cam.valid = true;
    in.depthValid = true;
    in.outdoors = true;
    in.aspect = 21.0f / 9.0f;  // ultrawide: tanX follows the target
    Uniforms u;
    build_uniforms(profile(ProfileId::Day), in, u);
    assert(near(u.v[0][0], 0.5f * 21.0f / 9.0f) && near(u.v[0][1], 0.5f));
    assert(near(u.v[1][0], 0.0f) && near(u.v[1][1], 0.0f) && near(u.v[1][2], 1.0f) && near(u.v[1][3], 500.0f));
    // the ray through the bottom edge (ndc y = -1) descends tanY per unit of depth: it meets the sea at z = 1000
    const float dy = u.v[1][0] + (-1.0f * u.v[0][1]) * u.v[1][2];
    assert(near(u.v[1][3] + 1000.0f * dy, 0.0f, 1e-3f));
    assert(u.v[2][3] > 0 && u.v[3][3] > 0 && u.v[7][2] == 1.0f);
    in.linearInput = true;  // flags: depth 1 + linear 2
    build_uniforms(profile(ProfileId::Day), in, u);
    assert(u.v[7][2] == 3.0f);
    in.linearInput = false;
    // looking down 45 degrees: forward.y = -0.7071
    in.cam.center[1] = 500 - 1000, in.cam.center[2] = 1000;
    build_uniforms(profile(ProfileId::Day), in, u);
    assert(near(u.v[1][0], -0.70711f, 1e-4f) && near(u.v[1][2], 0.70711f, 1e-4f));
    // without depth or camera: no atmosphere, no sea response, the grade still applies
    in.depthValid = false;
    build_uniforms(profile(ProfileId::Day), in, u);
    assert(u.v[2][3] == 0 && u.v[3][3] == 0 && u.v[7][2] == 0 && u.v[7][0] == 1.0f);
    in.depthValid = true;
    in.cam.valid = false;
    build_uniforms(profile(ProfileId::Day), in, u);
    assert(u.v[2][3] == 0);
    // indoors: the game's fog colour is not used, the sea response is off
    in.cam.valid = true;
    in.outdoors = false;
    in.gameFog[0] = 1, in.gameFog[1] = 0, in.gameFog[2] = 0;
    build_uniforms(profile(ProfileId::Interior), in, u);
    assert(near(u.v[2][0], profile(ProfileId::Interior).haze[0]) && u.v[3][3] == 0);
    // atmosphere control scales opacity, capped
    in.controls.atmosphere = 2.0f;
    build_uniforms(profile(ProfileId::Storm), in, u);
    assert(u.v[2][3] <= 0.75f);
    for (auto& row : u.v)
        for (float v : row) assert(std::isfinite(v));
    // the TV picture test
    assert(is_tv_scene(1280, 720) && is_tv_scene(1920, 1080) && !is_tv_scene(854, 480) && !is_tv_scene(640, 360 * 2));
}

static void shader_source() {
    // both backends compile the same body (great_sea_shader_test compiles them); the entry points exist
    assert(std::strstr(shader_common(), "vec3 gs_shade("));
    assert(std::strstr(shader_glsl_main(), "gs_shade(") && std::strstr(shader_msl_main(), "fragment float4 gs_fs"));
    // no GLSL-only constructs that MSL rejects
    for (const char* bad : {"inout ", "texture(", "gl_", "uniform "})
        assert(!std::strstr(shader_common(), bad) && !std::strstr(contact_shader(), bad));
    // the contact hook: both mains sample the pairs and pass the multiplier in
    assert(std::strstr(contact_shader(), "vec3 gs_contact(") && std::strstr(contact_shader(), "float gs_contact_radius("));
    // nothing darkens on or around characters: world pixels only, and a character among the taps leaves the pixel alone
    assert(std::strstr(contact_shader(), "gs_tag(alpha) != 1") && std::strstr(contact_shader(), "== 3) return vec3(1.0);"));
    assert(std::strstr(shader_glsl_main(), "gs_contact(") && std::strstr(shader_msl_main(), "gs_contact("));
}

static void materials() {
    // the traits measured on Outset Island (tools/great_sea_shader_map.py)
    ShaderTraits link{6, true, 2, 0}, prop{6, true, 2, 0}, ground{5, true, 3, 0}, cliff{4, true, 3, 0}, sea{5, false, 3, 0},
        surf{3, false, 3, 0}, hud{1, false, 0, 2}, sky{1, false, 0, 0}, regsOnly{6, true, 2, 4};
    assert(classify(link) == Material::Actor && classify(prop) == Material::Actor);
    assert(classify(ground) == Material::World && classify(cliff) == Material::World);
    assert(classify(sea) == Material::Water && classify(surf) == Material::Water);
    assert(classify(hud) == Material::Other && classify(sky) == Material::Other && classify(regsOnly) == Material::Other);
    // the tag survives a two-bit alpha (RGB10A2) and an 8-bit one
    for (Material m : {Material::Other, Material::World, Material::Water, Material::Actor}) {
        const float a = tag_alpha(m);
        assert(tag_of(a) == m);
        assert(tag_of(std::round(a * 3.0f) / 3.0f) == m && tag_of(std::round(a * 255.0f) / 255.0f) == m);
    }
    assert(tag_of(-1.0f) == Material::Other && tag_of(2.0f) == Material::Actor);
    // the rewrite: the tag before every return of the entry point, after the shader's own output
    std::string src = "out.passPixelColor0 = x;\nif (a) { return out; }\nreturn out;\n";
    assert(add_tag_write(src, "out.passPixelColor0", "return out;", Material::Actor));
    assert(src == "out.passPixelColor0 = x;\nif (a) { out.passPixelColor0.w = 1.000000;\nreturn out; }\n"
                  "out.passPixelColor0.w = 1.000000;\nreturn out;\n");
    std::string none = "return out;";
    assert(!add_tag_write(none, "out.passPixelColor0", "return out;", Material::World) && none == "return out;");
    std::string noReturn = "out.passPixelColor0 = x;";
    assert(!add_tag_write(noReturn, "out.passPixelColor0", "return out;", Material::World));
    // the flags: tags only with depth; the characters' strength packed above them
    FrameInputs in;
    in.depthValid = true;
    in.cam.eye[0] = 0, in.cam.eye[1] = 500, in.cam.eye[2] = 0;
    in.cam.center[0] = 0, in.cam.center[1] = 500, in.cam.center[2] = 1000;
    in.cam.up[0] = 0, in.cam.up[1] = 1, in.cam.up[2] = 0;
    in.cam.znear = 10, in.cam.zfar = 200000, in.cam.tanY = 0.5f, in.cam.valid = true;
    in.tags = true;
    in.controls.characters = 1.4f;
    Uniforms u;
    build_uniforms(profile(ProfileId::Day), in, u);
    const int flags = int(u.v[7][2] + 0.5f);
    assert((flags & 1) && (flags & 4) && (flags / 8) % 256 == 140 && flags / 2048 == 100);
    // both strengths at their maximum stay exact in the float and do not overlap
    in.controls.characters = kCharactersMax, in.controls.shadows = kShadowsMax;
    build_uniforms(profile(ProfileId::Day), in, u);
    const float packed = u.v[7][2];
    assert(packed == std::floor(packed) && (int(packed) / 8) % 256 == 200 && int(packed) / 2048 == 200);
    in.controls.characters = 1.4f, in.controls.shadows = 1.0f;
    in.depthValid = false;
    build_uniforms(profile(ProfileId::Day), in, u);
    assert(!(int(u.v[7][2] + 0.5f) & 4));
    assert(clamp(Controls{1, 1, 1, 1, 9.0f}).characters == kCharactersMax);
    assert(clamp(Controls{1, 1, 1, 1, 1, -2.0f}).shadows == 0.0f && clamp(Controls{1, 1, 1, 1, 1, NAN}).shadows == 1.0f);
}

static size_t count(const std::string& s, const std::string& what) {
    size_t n = 0;
    for (size_t p = s.find(what); p != std::string::npos; p = s.find(what, p + 1)) n++;
    return n;
}
// the character light rewrite (great_sea_lighting.h) on a made-up program of the translated shape
static void character_lighting() {
    const std::string head =
        "struct FragmentIn {\nfloat4 position [[position]];\nfloat4 passParameterSem5 [[user(locn0)]];\n"
        "float4 passParameterSem6 [[user(locn1)]];\nfloat4 passParameterSem7 [[user(locn2)]];\n"
        "float4 passParameterSem11 [[user(locn3)]];\n};\n"
        "fragment FragmentOut main0(FragmentIn in [[stage_in]], constant SupportBuffer& supportBuffer [[buffer(0)]], "
        "texture2d<float> tex5 [[texture(5)]], sampler samplr5 [[sampler(5)]]) {\nFragmentOut out;\r\n"
        "R2f = in.passParameterSem5;\nR8f = in.passParameterSem11;\nR8f.x = mul_nonIEEE(R8f.x, R9f.x);\n"
        "R12f.y = -(R2f.x) + as_type<float>(supportBuffer.remapped[0].x);\n";
    const std::string ramp = "R8f.x = (tex5.sample(samplr5, float2(R8f.x,R8f.y), bias(supportBuffer.tex5LodBias)).x);\n";
    const std::string tail = "out.passPixelColor0 = R0f;\nif (a) { return out; }\nreturn out;\n}\n";
    std::string src = head + ramp + tail;
    assert(add_character_lighting(src));
    assert(count(src, "gs_ramp(tex5, samplr5, float2(R8f.x,R8f.y), supportBuffer.tex5LodBias, gsLight.x).x); gsRamp = R8f.x;") == 1);
    assert(count(src, "R2f = gs_shade_colour(in.passParameterSem5, in.passParameterSem7, gsLight.x);") == 1);
    assert(count(src, "constant float4& gsLight [[buffer(30)]]") == 1 && count(src, "float gsRamp = 1.0;") == 1);
    assert(count(src, "gs_char_light(out.passPixelColor0.xyz, in.passParameterSem7, in.passParameterSem6, true") == 2 &&
           count(src, "gsRamp, as_type<float3>(supportBuffer.remapped[0].xyz), gsLight.x)") == 2 && count(src, "template<typename T> float4 gs_ramp") == 1);
    assert(src.find("gs_char_light(out") < src.find("return out; }"));  // before each return, after the output
    assert(add_tag_write(src, "out.passPixelColor0", "return out;", Material::Actor));  // the tag still follows
    // no view vector (Sem6): the light, no rim
    std::string noView = head + ramp + tail;
    noView.erase(noView.find("float4 passParameterSem6"), std::strlen("float4 passParameterSem6 [[user(locn1)]];\n"));
    assert(add_character_lighting(noView) && count(noView, "float4(0.0), false") == 2 && count(noView, "gs_ramp(tex5") == 1);
    // the shape differs: unchanged
    std::string noShade = head + ramp + tail;
    noShade.replace(noShade.find("R2f = in.passParameterSem5;"), 27, "R2f = R3f;");
    for (std::string bad : {head + tail, head + ramp + ramp + tail, noShade}) {  // no ramp, two, no shade colour read
        const std::string before = bad;
        assert(!add_character_lighting(bad) && bad == before);
    }
    std::string otherReg = head + "R8f.x = (tex5.sample(samplr5, float2(R7f.x,R7f.y), bias(supportBuffer.tex5LodBias)).x);\n" + tail;
    assert(!add_character_lighting(otherReg));  // a sample not at the ramp coordinate is not the ramp
}

// wind (great_sea_wind.h): plants fall in bands along the wind, a gust's peak moves downwind, the yaw is the
// game's atan2(x, z), strength 0 keeps the game's tilt
// world materials (great_sea_material.h): the colour classes, the row's clamps, the shader wiring
// the cinematic camera (great_sea_cinema.h): easing, the row, the blur radius, the shader text
static void cinema() {
    CinemaState c;
    step_cinema(c, true, false, kCinemaEaseSeconds * 0.25f);
    assert(std::fabs(c.amount - 0.25f) < 1e-5f && c.bars == 0.0f);
    step_cinema(c, true, true, 10.0f);  // a long frame steps a quarter second at most
    assert(std::fabs(c.amount - (0.25f + 0.25f / kCinemaEaseSeconds)) < 1e-5f && c.bars > 0.0f);
    for (int i = 0; i < 10; i++) step_cinema(c, true, true, 0.1f);
    assert(c.amount == 1.0f && c.bars == 1.0f);
    step_cinema(c, false, true, std::nanf(""));
    assert(c.amount == 1.0f);  // a bad frame time changes nothing
    for (int i = 0; i < 10; i++) step_cinema(c, false, true, 0.1f);
    assert(c.amount == 0.0f && c.bars == 0.0f);
    float row[4];
    build_cinema(row, CinemaState{1.0f, 1.0f}, 800.0f, 1.0f);
    assert(row[0] == 1.0f && row[1] == 800.0f && row[2] == kCinemaBlur && std::fabs(row[3] - kCinemaBars) < 1e-6f);
    assert(kCinemaBars > 0.12f && kCinemaBars < 0.13f);  // 2.39:1 from 16:9
    build_cinema(row, CinemaState{1.0f, 0.0f}, 0.0f, 1.0f);  // no focus: no blur
    assert(row[0] == 0.0f && row[3] == 0.0f);
    build_cinema(row, CinemaState{0.5f, 0.0f}, 800.0f, std::nanf(""));
    assert(row[0] == 0.0f);
    build_cinema(row, CinemaState{1.0f, 0.0f}, 800.0f, 2.0f);
    assert(row[0] == 1.0f && row[2] == 2.0f * kCinemaBlur);
    assert(cinema_coc(800.0f, 800.0f) == 0.0f && cinema_coc(1e6f, 800.0f) == kCinemaBlur);
    assert(cinema_coc(400.0f, 800.0f) == 0.0f && cinema_coc(1600.0f, 800.0f) > 0.0f);  // the foreground stays sharp
    assert(std::strstr(cinema_shader(), "t > 0.0 ? gs_ss(0.08, 0.6, t) : 0.0;"));        // (the shader's curve)
    assert(cinema_strength(nullptr) == 1.0f && cinema_strength("0") == 0.0f && cinema_strength("9") == 2.0f);
    assert(!letterbox_wanted(nullptr) && !letterbox_wanted("0") && letterbox_wanted("1"));
    SeaInputs in;
    in.camValid = true, in.center[2] = 600.0f, in.cinema = 1.0f;
    SeaUniforms u;
    build_sea(in, u);
    assert(u.s[11][1] == 600.0f && u.s[11][0] == std::min(cinema_strength(std::getenv("WWHD_GREAT_SEA_CINEMA")), 1.0f));
    // a conversation at sea: the camera centred near Link (600), the partner in the water further off (1500, to the
    // side): the focus moves behind the partner, so neither is soft; one behind the camera changes nothing
    in.subjects = 2;
    in.subject[0][0] = 700.0f, in.subject[0][2] = 1500.0f;
    in.subject[1][2] = -300.0f;
    build_sea(in, u);
    assert(std::fabs(u.s[11][1] - 1500.0f * kCinemaSubjectMargin) < 0.01f && cinema_coc(1500.0f, u.s[11][1]) == 0.0f);
    assert(cinema_coc(1e5f, u.s[11][1]) == kCinemaBlur);  // the far sea and sky still soften
    in.subject[0][2] = 200.0f;                           // a nearer partner: the camera's centre stays the focus
    build_sea(in, u);
    assert(u.s[11][1] == 600.0f);
    in.cinemaHold = true;  // a conversation whose partner was not found: no blur
    build_sea(in, u);
    assert(u.s[11][0] == 0.0f);
    assert(std::strstr(sea_shader(), "vec4 s11;") && std::strstr(cinema_shader(), "vec3 gs_cinema_dof(") &&
           std::strstr(cinema_shader(), "vec3 gs_cinema_bars("));
    std::printf("cinema: easing, row, blur radius, shader text\n");
}

static void world_materials() {
    using namespace great_sea;
    auto top = [](MaterialWeights w) {
        const float v[4] = {w.grass, w.wood, w.sand, w.stone};
        return int(std::max_element(v, v + 4) - v);
    };
    assert(top(material_classes(0.20f, 0.55f, 0.05f)) == 0);  // grass green
    assert(top(material_classes(0.12f, 0.05f, 0.02f)) == 1);  // dark wood brown
    assert(top(material_classes(0.70f, 0.55f, 0.20f)) == 2);  // sand, thatch
    assert(top(material_classes(0.30f, 0.31f, 0.33f)) == 3);  // grey stone
    assert(top(material_classes(0.05f, 0.08f, 0.30f)) == 3);  // blue-painted rock: no other class
    const MaterialWeights g = material_classes(0.4f, 0.4f, 0.4f);
    assert(g.grass == 0.0f && g.wood == 0.0f && g.sand == 0.0f && g.stone == 1.0f);
    float row[4];
    build_material(row, 1.0f);
    assert(row[0] == 1.0f && row[1] == 0.0f);
    build_material(row, NAN);
    assert(row[0] == 0.0f);
    build_material(row, 9.0f);
    assert(row[0] == 2.0f);
    assert(material_strength(nullptr) == 1.0f && material_strength("0") == 0.0f && material_strength("5") == 2.0f);
    SeaInputs in;
    SeaUniforms u;
    build_sea(in, u);
    assert(u.s[10][0] == material_strength(std::getenv("WWHD_GREAT_SEA_MATERIALS")));
    assert(std::strstr(sea_shader(), "vec4 s10;") && std::strstr(material_shader(), "vec3 gs_material("));
    assert(std::strstr(shader_glsl_prefix(), "vec4 e10;") && std::strstr(shader_glsl_main(), "gx.e10"));
    assert(std::string(debug_name(Debug::Materials)) == "Materials");
}

static void wind() {
    namespace w = great_sea_wind;
    assert(w::slot_of(0.0f, 0.0f, 1.0f, 0.0f) == 0 && w::slot_of(w::kBand * 1.5f, 999.0f, 1.0f, 0.0f) == 1);
    assert(w::slot_of(-w::kBand * 0.5f, 0.0f, 1.0f, 0.0f) == 7 && w::slot_of(w::kBand * 8.5f, 0.0f, 1.0f, 0.0f) == 0);
    auto peak = [&](uint32_t t) { int best = 0; for (int j = 1; j < w::kSlots; j++) if (w::gust(j, t) > w::gust(best, t)) best = j; return best; };
    const int p0 = peak(1000), p1 = peak(1000 + uint32_t(w::kGustSteps / w::kSlots) + 1);
    assert((p1 - p0 + w::kSlots) % w::kSlots == 1);  // one band downwind after an eighth of a wave
    for (uint32_t t = 0; t < 2000; t += 37)
        for (int j = 0; j < w::kSlots; j++) assert(w::gust(j, t) >= 0.0f && w::gust(j, t) <= 1.0f);
    assert(w::yaw(1.0f, 0.0f) == 16384 && w::yaw(0.0f, 1.0f) == 0 && w::yaw(0.0f, -1.0f) == -32768);
    assert(w::lean(3000, 0.6f, 0.5f, 0.0f, 1.0f) == 3000 && w::lean(32000, 1.0f, 1.0f, 2.0f, 1.0f) == 7500);
    assert(w::lean(0, 1.0f, 1.0f, 1.0f, 1.0f) > w::lean(0, 1.0f, 0.0f, 1.0f, 1.0f));
    assert(w::rustle(200, 0.6f, 0.0f, 1.0f) == 200 && w::rustle(200, 0.6f, 1.0f, 1.0f) > 200 && w::rustle(30000, 1.0f, 1.0f, 2.0f) == 3000);
}

// shadows (great_sea_shadows.h) on made-up programs: a mask with two compare taps at c + o and c + 1.5 o weighted
// 0.8 / 0.2 (radius uniform 19), and a 3-tap blur with the Gaussian's weights
static void shadows() {
    const std::string tap1 = "R3i.x = as_type<int>(float4(tex1.sample_compare(samplr1, float2(as_type<float>(R3i.x), as_type<float>(R3i.y)), "
                             "uint(rint(as_type<float>(R3i.z))), as_type<float>(R3i.w))).x);\n";
    std::string tap2 = tap1;
    for (size_t p; (p = tap2.find("R3i")) != std::string::npos;) tap2.replace(p, 3, "R0i");
    const std::string mask =
        "struct SupportBuffer {\nint4 remapped[20];\n};\n"
        "fragment FragmentOut main0(FragmentIn in [[stage_in]], constant SupportBuffer& supportBuffer [[buffer(0)]], "
        "depth2d_array<float> tex1 [[texture(1)]], sampler samplr1 [[sampler(1)]]) {\nFragmentOut out;\n"
        "PV0iz = as_type<int>(as_type<float>(PV1iw) * as_type<float>(supportBuffer.remapped[19].x));\n" + tap1 + tap2 +
        "PV0iz = as_type<int>(as_type<float>(R3i.x) * as_type<float>(0x3f4ccccd));\n"
        "R4i.y = as_type<int>(as_type<float>(R0i.x) * as_type<float>(0x3e4ccccd) + as_type<float>(PV0iz));\nreturn out;\n}\n";
    std::string src = mask;
    assert(add_shadow_filter(src, true));
    assert(count(src, "sample_compare(") == 3 && count(src, "gsC + gsP[gsI] * gsR") == 1 && count(src, "float gs_shadow_step(") == 1);
    assert(count(src, "constant float4& gsShadow [[buffer(30)]]") == 1 && count(src, "R3i.x = as_type<int>(gsS);") == 1);
    assert(src.find("float gs_shadow_step(") < src.find("fragment FragmentOut"));
    std::string oneTap = mask;
    oneTap.erase(oneTap.find(tap2), tap2.size());
    std::string noWeights = mask;
    noWeights.replace(noWeights.find("0x3e4ccccd"), 10, "0x3e800000");
    for (std::string other : {oneTap, noWeights}) {
        const std::string before = other;
        assert(!add_shadow_filter(other, true) && other == before);
    }
    const std::string blur =
        "struct SupportBuffer {\nfloat tex0LodBias;\n};\n"
        "fragment FragmentOut main0(FragmentIn in [[stage_in]], constant SupportBuffer& supportBuffer [[buffer(0)]], "
        "texture2d<float> tex0 [[texture(0)]], sampler samplr0 [[sampler(0)]]) {\nFragmentOut out;\n"
        "PV0fx = R1f.w * as_type<float>(0x3e969697);\nR0f.x = R0f.x * as_type<float>(0x3eb4b4b5) + PV0fx;\n"
        "out.passPixelColor0 = as_type<float4>(wwhd_finite(float4(R0f.x, R0f.y, R0f.z, R0f.w)));\nreturn out;\n}\n";
    std::string b = blur;
    assert(add_shadow_restep(b, true) && count(b, "out.passPixelColor0.y = gs_shadow_restep(out.passPixelColor0.y, gsShadow.x);") == 1);
    assert(b.find("gs_shadow_restep(out") > b.find("out.passPixelColor0 = ") && b.find("gs_shadow_restep(out") < b.find("return out;"));
    std::string twoTex = blur;
    twoTex.insert(twoTex.find(") {\nFragmentOut"), ", texture2d<float> tex1 [[texture(1)]]");
    const std::string kept = twoTex;
    assert(!add_shadow_restep(twoTex, true) && twoTex == kept);
}

// the rupee jewel (great_sea_jewel.h) on a made-up program of the rupee program's shape: two textures (the ramp at
// Sem7, the sphere map at Sem6), fog in Sem2, four uniform registers, a glow output with the luma weights
static void jewel() {
    const std::string prog =
        "struct SupportBuffer {\nint4 remapped[4];\nfloat tex2LodBias;\nfloat tex3LodBias;\n};\n"
        "struct FragmentIn {\nfloat4 position [[position]];\nfloat4 passParameterSem2 [[user(locn0)]];\n"
        "float4 passParameterSem6 [[user(locn1)]];\nfloat4 passParameterSem7 [[user(locn2)]];\n};\n"
        "fragment FragmentOut main0(FragmentIn in [[stage_in]], constant SupportBuffer& supportBuffer [[buffer(0)]], "
        "texture2d<float> tex2 [[texture(0)]], sampler samplr2 [[sampler(0)]], texture2d<float> tex3 [[texture(1)]], "
        "sampler samplr3 [[sampler(1)]]) {\nFragmentOut out;\nR0f = in.passParameterSem2;\nR1f = in.passParameterSem6;\n"
        "R2f = in.passParameterSem7;\nR2f.xyz = (tex3.sample(samplr3, float2(R2f.x,R2f.y), bias(supportBuffer.tex3LodBias)).xyz);\n"
        "R1f.xyz = (tex2.sample(samplr2, float2(R1f.x,R1f.y), bias(supportBuffer.tex2LodBias)).xyz);\n"
        "PV0fx = R1f.z * as_type<float>(0x3da7ef9e);\nR123f.x = R1f.y * as_type<float>(0x3f1c01a3) + PV0fx;\n"
        "R127f.y = R1f.x * as_type<float>(0x3e9e00d2) + R123f.x;\nout.passPixelColor0 = R1f;\nout.passPixelColor1 = R2f;\n"
        "return out;\n}\n";
    std::string src = prog;
    assert(add_jewel(src));
    assert(count(src, "out.passPixelColor0.xyz = gs_jewel(") == 1 && count(src, "float3 gs_jewel(") == 1 && count(src, "vec") == 0);
    assert(count(src, "constant float4& gsLight [[buffer(30)]]") == 1);
    assert(src.find("gs_jewel(out") < src.find("return out;") && src.find("float3 gs_jewel(") < src.find("fragment FragmentOut"));
    assert(count(src, "out.passPixelColor0.w = mix(out.passPixelColor0.w, 1.0, ") == 1);
    std::string dbg = prog;
    assert(add_jewel(dbg, 2) && count(dbg, "gsLight.x, 2);") == 1);
    // other programs: unchanged (no glow weights; a third texture; another fog interpolant)
    std::string noGlow = prog;
    noGlow.replace(noGlow.find("0x3f1c01a3"), 10, "0x3f000000");
    std::string third = prog;
    third.insert(third.find(") {\nFragmentOut"), ", texture2d<float> tex4 [[texture(2)]]");
    std::string sem3 = prog;
    sem3.insert(sem3.find("};\nfragment"), "float4 passParameterSem3 [[user(locn3)]];\n");
    for (std::string other : {noGlow, third, sem3}) {
        const std::string before = other;
        assert(!add_jewel(other) && other == before);
    }
    // the rupee models the shadow pass leaves out: several kinds remembered, the oldest replaced after 8
    RupeeModels m;
    assert(!m.has({1, 2, 3}));
    m.note({1, 2, 3}); m.note({4, 5, 6}); m.note({1, 2, 3});
    assert(m.has({1, 2, 3}) && m.has({4, 5, 6}) && !m.has({7, 8, 9}) && m.n == 2);
    for (uint32_t i = 10; i < 17; ++i) m.note({i, 0, 0});
    assert(m.n == 8 && !m.has({1, 2, 3}) && m.has({4, 5, 6}) && m.has({16, 0, 0}));
}

static void sky_and_air() {
    const float eye[3] = {0, 100, 0}, center[3] = {0, 100, 1000}, up[3] = {0, 1, 0};
    float uv[2], v[3];
    // straight ahead: the screen centre; up and to the right: upper right (uv origin top left); behind: none
    const float ahead[3] = {0, 0, 1};
    assert(sun_on_screen(eye, center, up, 0.5f, 16.0f / 9.0f, ahead, uv, v) && near(uv[0], 0.5f) && near(uv[1], 0.5f) && near(v[2], 1.0f));
    float ur[3] = {-0.2f, 0.2f, 1.0f};  // (looking along +z with y up, right is -x: r = forward x up)
    assert(sun_on_screen(eye, center, up, 0.5f, 16.0f / 9.0f, ur, uv, v) && uv[0] > 0.5f && uv[1] < 0.5f);
    // the right edge: x / (z tanY aspect) = 1
    float edge[3] = {-0.5f * 16.0f / 9.0f, 0, 1};
    assert(sun_on_screen(eye, center, up, 0.5f, 16.0f / 9.0f, edge, uv, v) && near(uv[0], 1.0f, 1e-4f));
    const float behind[3] = {0, 0.3f, -1};
    assert(!sun_on_screen(eye, center, up, 0.5f, 16.0f / 9.0f, behind, uv, v));
    assert(!sun_on_screen(eye, eye, up, 0.5f, 16.0f / 9.0f, ahead, uv, v));  // degenerate camera

    SkyInputs in;
    for (int i = 0; i < 3; i++) in.eye[i] = eye[i], in.center[i] = center[i], in.up[i] = up[i];
    const float low[3] = {0.1f, 0.15f, 1.0f};
    for (int i = 0; i < 3; i++) in.sun[i] = low[i];
    in.sunValid = true, in.outdoors = true, in.depth = true;
    SkyUniforms s;
    build_sky(in, s);
    assert(s.v[0][2] > 0.1f && s.v[0][2] <= kShaftMax && s.v[0][3] > 0 && s.v[1][3] > 0);
    const SkyUniforms day = s;
    // sunset: a warmer light and a stronger band; night: no shafts, a cool band
    in.warmth = 1;
    build_sky(in, s);
    assert(s.v[2][0] / s.v[2][2] > day.v[2][0] / day.v[2][2] && s.v[1][3] > day.v[1][3]);
    in.warmth = 0, in.daylight = 0;
    build_sky(in, s);
    assert(s.v[0][2] == 0 && s.v[2][2] > s.v[2][0] && s.v[1][3] > 0);
    in.daylight = 1;
    // the sun behind the camera, or set: no shafts, the band stays
    for (int i = 0; i < 3; i++) in.sun[i] = behind[i];
    build_sky(in, s);
    assert(s.v[0][2] == 0 && s.v[1][3] > 0);
    in.sun[0] = 0, in.sun[1] = -0.3f, in.sun[2] = 1;
    build_sky(in, s);
    assert(s.v[0][2] == 0);
    // off: indoors, without depth, without a sun (shafts only), with the atmosphere at 0, in a storm (shafts, band)
    for (int i = 0; i < 3; i++) in.sun[i] = low[i];
    in.sunValid = false;
    build_sky(in, s);
    assert(s.v[0][2] == 0 && s.v[1][3] > 0);
    in.sunValid = true;
    in.storm = 1;
    build_sky(in, s);
    assert(s.v[0][2] == 0 && s.v[1][3] == 0);
    in.storm = 0;
    in.atmosphere = 0;
    build_sky(in, s);
    assert(s.v[0][2] == 0 && s.v[0][3] == 0 && s.v[1][3] == 0);
    in.atmosphere = 1;
    in.outdoors = false;
    build_sky(in, s);
    for (auto& row : s.v)
        for (float x : row) assert(x == 0);
    in.outdoors = true, in.depth = false;
    build_sky(in, s);
    assert(s.v[0][2] == 0 && s.v[1][3] == 0);
    // the developer override
    float d[3];
    assert(parse_sun("0,2,0", d) && near(d[1], 1.0f) && !parse_sun("x", d) && !parse_sun(nullptr, d) && !parse_sun("0,0,0", d));
    // the body has the sky functions, in the common subset
    assert(std::strstr(shader_common(), "struct GSSky") && std::strstr(shader_common(), "vec3 gss_air("));
    for (const char* bad : {"inout ", "texture(", "gl_", "uniform "}) assert(!std::strstr(sky_shader(), bad));
}

static void sea_block() {
    // the sea's block (great_sea_sea.h): world basis, wrapped eye and clock, sun only by day with the camera known
    SeaInputs in;
    in.eye[0] = -300000.5f, in.eye[1] = 500, in.eye[2] = 123456.0f;
    in.center[0] = in.eye[0] + 1000, in.center[1] = 400, in.center[2] = in.eye[2];
    in.camValid = true;
    in.sun[0] = 0, in.sun[1] = 2, in.sun[2] = 2;
    in.sunVisible = true;
    in.daylight = 1, in.warmth = 0.3f, in.storm = 0.25f, in.seconds = 2500.0f;
    SeaUniforms u;
    build_sea(in, u);
    for (auto& row : u.s)
        for (float v : row) assert(std::isfinite(v));
    // forward points along +x and slightly down; right = forward x up is horizontal (+z here)
    assert(u.s[1][0] > 0.99f && near(u.s[1][1], 0.0f) && near(u.s[1][2], 0.0f) && near(u.s[1][3], 1.0f));
    assert(u.s[2][0] > 0.09f && near(u.s[2][1], 0.0f));  // true up leans forward when looking down
    // the basis is the one basis_heights gives the main block (its .y parts): together a unit forward
    Camera cam;
    for (int i = 0; i < 3; i++) cam.eye[i] = in.eye[i], cam.center[i] = in.center[i], cam.up[i] = in.up[i];
    float h[3];
    assert(basis_heights(cam, h));
    assert(near(u.s[1][0] * u.s[1][0] + h[0] * h[0] + u.s[1][1] * u.s[1][1], 1.0f, 1e-4f));
    assert(near(u.s[2][0] * u.s[2][0] + h[2] * h[2] + u.s[2][1] * u.s[2][1], 1.0f, 1e-4f));
    // the wrapped eye is in [0, period) and congruent to the eye
    for (int i : {2, 3}) assert(u.s[2][i] >= 0 && u.s[2][i] < kSeaPeriod);
    assert(near(std::fmod(u.s[2][2] - in.eye[0], kSeaPeriod), 0.0f, 0.1f));
    assert(near(u.s[2][3], std::fmod(123456.0f, kSeaPeriod), 0.01f));
    assert(u.s[3][0] >= 0 && u.s[3][0] < kSeaTimeWrap && near(u.s[3][0], 2500.0f - 2 * kSeaTimeWrap, 1e-3f));
    // the sun is normalised; glint = daylight x clear sky
    assert(near(u.s[0][1], std::sqrt(0.5f)) && near(u.s[3][1], 0.75f) && u.s[3][2] == 1.0f && near(u.s[3][3], 0.3f));
    // no sparkles at night, without the sun or without a camera; no foam pattern without a camera
    SeaInputs night = in;
    night.daylight = 0;
    build_sea(night, u);
    assert(u.s[3][1] == 0.0f);
    SeaInputs noSun = in;
    noSun.sunVisible = false;
    build_sea(noSun, u);
    assert(u.s[3][1] == 0.0f && u.s[0][1] == 1.0f);
    SeaInputs noCam = in;
    noCam.camValid = false;
    build_sea(noCam, u);
    assert(u.s[3][1] == 0.0f && u.s[3][2] == 0.0f && u.s[2][2] == 0.0f);
    SeaInputs bad = in;
    bad.daylight = NAN, bad.eye[0] = INFINITY, bad.seconds = NAN;
    build_sea(bad, u);
    for (auto& row : u.s)
        for (float v : row) assert(std::isfinite(v));
    assert(sea_wrap(-1.0f, 8.0f) == 7.0f && sea_wrap(8.0f, 8.0f) == 0.0f);
    // the shader part is assembled into the common body, before gs_shade calls it
    const char* body = shader_common();
    const char* fn = std::strstr(body, "vec3 gs_sea(");
    assert(fn && fn < std::strstr(body, "vec3 gs_shade(") && std::strstr(body, "c = gs_sea("));
}

static void sea_shore() {
    // the shore row (great_sea_sea_shore.h): caustic light by day under a clear sun, the env strength parsed and
    // clamped (0 = the old look), never NaN
    assert(sea_shore_strength(nullptr) == 1.0f && sea_shore_strength("") == 1.0f && sea_shore_strength("0") == 0.0f);
    assert(sea_shore_strength("1.5") == 1.5f && sea_shore_strength("9") == 2.0f && sea_shore_strength("-1") == 0.0f);
    assert(sea_shore_strength("nan") == 1.0f);
    SeaInputs in;
    in.daylight = 1, in.sunVisible = true;
    float row[4];
    build_sea_shore(in, row);
    assert(near(row[0], 1.0f) && row[1] == 0.0f && row[2] == 0.0f && row[3] >= 0.0f && row[3] <= 2.0f);
    in.storm = 1;
    build_sea_shore(in, row);
    assert(near(row[0], 0.2f));
    in.storm = 0, in.sunVisible = false;
    build_sea_shore(in, row);
    assert(near(row[0], 0.4f));
    in.daylight = 0;
    build_sea_shore(in, row);
    assert(row[0] == 0.0f);
    in.daylight = NAN, in.storm = INFINITY;
    build_sea_shore(in, row);
    for (float v : row) assert(std::isfinite(v));
    // its shader text is in the pass, and stays in the common subset
    const char* t = sea_shader_shore();
    assert(std::strstr(shader_common(), "gssh_near("));
    for (const char* bad : {"inout ", "texture(", "gl_", "uniform ", "mod("}) assert(!std::strstr(t, bad));
}

static void sea_reflect() {
    // row 4 (great_sea_sea_reflect.h): the env strength, the horizon glow's sun factor
    assert(sea_reflect_strength(nullptr) == 1.0f && sea_reflect_strength("") == 1.0f && sea_reflect_strength("0") == 0.0f);
    assert(sea_reflect_strength("5") == 2.0f && sea_reflect_strength("-1") == 0.0f && sea_reflect_strength("0.5") == 0.5f);
    assert(sea_reflect_strength("nan") == 1.0f && sea_reflect_strength("x") == 0.0f);
    SeaInputs in;
    in.sunVisible = true, in.daylight = 1, in.storm = 0.5f;
    float row[4];
    build_sea_reflect_with(in, row, 1.0f);
    assert(near(row[0], 0.5f) && row[3] == 1.0f);
    build_sea_reflect_with(in, row, 0.0f);
    assert(row[3] == 0.0f);
    in.sunVisible = false;  // night: no glow
    build_sea_reflect_with(in, row, 1.0f);
    assert(row[0] == 0.0f);
    in.sunVisible = true, in.daylight = NAN, in.storm = INFINITY;
    build_sea_reflect_with(in, row, NAN);
    for (float v : row) assert(std::isfinite(v));
    assert(row[3] == 0.0f);
    // the shader text is in the common body, the march bounded
    assert(std::strstr(shader_common(), "vec3 gsr_world(") && std::strstr(shader_common(), "#define kReflSteps 14.0"));
}

static void sea_waves() {
    // great_sea_sea_waves.h: the env strength parses to 0..2 (default 1), the row stays finite
    assert(sea_waves_strength(nullptr) == 1.0f && sea_waves_strength("") == 1.0f && sea_waves_strength("x") == 1.0f);
    assert(sea_waves_strength("0") == 0.0f && sea_waves_strength("0.5") == 0.5f && sea_waves_strength("7") == 2.0f);
    assert(sea_waves_strength("-1") == 0.0f && sea_waves_strength("nan") == 1.0f && sea_waves_strength("inf") == 1.0f);
    SeaInputs in;
    in.daylight = NAN, in.eye[0] = INFINITY;
    float row[4];
    build_sea_waves(in, row);
    for (float v : row) assert(std::isfinite(v));
    assert(row[3] >= 0.0f && row[3] <= 2.0f);
    const char* body = shader_common();
    assert(std::strstr(body, "vec3 gs_sea_waves(") && std::strstr(body, "s.s6.w"));
}

static void sea_glint_row() {
    // row 5 (great_sea_sea_glint.h): the env strength, the moon direction x moonlight amount, night and clear sky only
    assert(glint_strength_from_env(nullptr) == 1.0f && glint_strength_from_env("") == 1.0f && glint_strength_from_env("x") == 1.0f);
    assert(glint_strength_from_env("0") == 0.0f && glint_strength_from_env("1.5") == 1.5f && glint_strength_from_env("9") == 2.0f);
    assert(glint_strength_from_env("-1") == 0.0f && glint_strength_from_env("nan") == 1.0f);
    SeaInputs in;
    in.camValid = true;
    in.moon[0] = 0, in.moon[1] = 3, in.moon[2] = 4;
    in.moonVisible = true;
    in.daylight = 0, in.storm = 0;
    float r[4];
    build_sea_glint(in, r, 1.0f);
    assert(r[3] == 1.0f && near(r[0], 0.0f) && near(r[1], 0.6f) && near(r[2], 0.8f));
    build_sea_glint(in, r, 0.0f);  // strength 0: the shader adds nothing (the moon is gated by s5.w)
    assert(r[3] == 0.0f);
    SeaInputs day = in;
    day.daylight = 1;
    build_sea_glint(day, r, 1.0f);
    assert(r[0] == 0.0f && r[1] == 0.0f && r[2] == 0.0f && r[3] == 1.0f);
    SeaInputs storm = in;
    storm.storm = 1;
    build_sea_glint(storm, r, 1.0f);
    assert(r[1] == 0.0f);
    SeaInputs hidden = in;
    hidden.moonVisible = false;
    build_sea_glint(hidden, r, 1.0f);
    assert(r[1] == 0.0f);
    SeaInputs bad = in;
    bad.moon[0] = NAN, bad.daylight = NAN, bad.storm = INFINITY;
    build_sea_glint(bad, r, NAN);
    for (float v : r) assert(std::isfinite(v));
    bad = in;
    bad.moon[1] = 0, bad.moon[2] = 0;
    build_sea_glint(bad, r, 1.0f);
    assert(r[1] == 0.0f);
    // the shader part names its row and its strengths
    assert(std::strstr(sea_shader_glint(), "s.s5.w") && std::strstr(sea_shader_glint(), "#define GSG_CREST"));
}

static void sea_weather_row() {
    // the weather row (great_sea_sea_weather.h): storm, rain, daylight, strength; all zero when off
    SeaInputs in;
    in.storm = 0.8f, in.rain = 0.5f, in.daylight = 1.0f;
    float row[4];
    build_sea_weather(in, row, 1.0f);
    assert(near(row[0], 0.8f) && near(row[1], 0.5f) && row[2] == 1.0f && row[3] == 1.0f);
    build_sea_weather(in, row, 0.0f);
    for (float v : row) assert(v == 0.0f);
    SeaInputs bad;
    bad.storm = NAN, bad.rain = 7.0f, bad.daylight = -INFINITY;
    build_sea_weather(bad, row, 5.0f);
    assert(row[0] == 0.0f && row[1] == 1.0f && row[2] == 0.0f && row[3] == 2.0f);
    build_sea_weather(in, row, NAN);
    for (float v : row) assert(v == 0.0f);
    assert(sea_weather_strength(nullptr) == 1.0f && sea_weather_strength("") == 1.0f && sea_weather_strength("0") == 0.0f &&
           sea_weather_strength("3") == 2.0f && sea_weather_strength("-1") == 0.0f && sea_weather_strength("0.5") == 0.5f);
    // the shader part has its function and named strengths, in the common subset
    const char* sh = sea_shader_weather();
    assert(std::strstr(sh, "vec3 gs_sea_weather(") && std::strstr(sh, "#define GSW_STORM_MIX"));
    for (const char* bad : {"inout ", "texture(", "gl_", "uniform ", "mod(", "atan("}) assert(!std::strstr(sh, bad));
}

// the wake row (great_sea_sea_wake.h): the boat relative to the eye, heading and speed packed, strength
static void sea_wake() {
    assert(wake_strength(nullptr) == 1.0f && wake_strength("") == 1.0f && wake_strength("0") == 0.0f);
    assert(wake_strength("5") == 2.0f && wake_strength("-1") == 0.0f && wake_strength("nan") == 1.0f);
    SeaInputs in;
    in.camValid = true;
    in.eye[0] = 1000, in.eye[2] = -500;
    in.shipValid = true;
    in.ship[0] = 1300, in.ship[2] = -100;
    in.shipYaw = -3.14159265f / 2;  // a quarter turn back: 3/4 turn
    in.shipSpeed = kWakeFullSpeed * 0.5f;
    float r[4];
    build_sea_wake(in, r, 1.0f);
    assert(near(r[0], 300.0f) && near(r[1], 400.0f) && r[3] == 1.0f);
    assert(std::floor(r[2]) == 384.0f && near(r[2] - std::floor(r[2]), 0.5f, 1e-3f));
    in.shipSpeed = kWakeFullSpeed * 10;  // the fraction never rounds into the heading
    build_sea_wake(in, r, 1.0f);
    assert(r[2] - std::floor(r[2]) < 1.0f && std::floor(r[2]) == 384.0f);
    in.shipYaw = 6.2831853f * 0.99999f;  // just below a full turn stays in 0..511
    build_sea_wake(in, r, 1.0f);
    assert(r[2] >= 0.0f && r[2] < 512.0f);
    // strength 0 turns the row off; no boat, a far boat, bad numbers or no camera: no trail (speed 0), strength kept
    build_sea_wake(in, r, 0.0f);
    assert(r[3] == 0.0f);
    for (int c = 0; c < 4; c++) {
        SeaInputs b = in;
        if (c == 0) b.shipValid = false;
        if (c == 1) b.ship[0] = in.eye[0] + kWakeShipRange * 2;
        if (c == 2) b.shipSpeed = NAN, b.shipYaw = INFINITY;
        if (c == 3) b.camValid = false;
        build_sea_wake(b, r, 1.0f);
        assert(r[0] == 0.0f && r[1] == 0.0f && r[2] == 0.0f && r[3] == 1.0f);
    }
    SeaUniforms u;
    build_sea(in, u);
    for (float v : u.s[9]) assert(std::isfinite(v));
    assert(std::strstr(shader_common(), "vec3 gs_sea_wake("));
}

// soft particles (great_sea_soft.h): which blends are faded and how, the fade, the MSL rewrite
static void soft_particles() {
    auto blend = [](uint32_t src, uint32_t fcn, uint32_t dst) { return src | fcn << 5 | dst << 8; };
    assert(soft_mode(blend(4, 0, 5)) == 1);  // over
    assert(soft_mode(blend(4, 0, 1)) == 1);  // alpha-weighted additive
    assert(soft_mode(blend(0x0B, 0, 0x0C)) == 1);
    assert(soft_mode(blend(1, 0, 1)) == 2);  // additive
    assert(soft_mode(blend(1, 0, 5)) == 2);  // premultiplied over
    assert(soft_mode(blend(1, 4, 1)) == 2);  // subtractive (dst - src)
    assert(soft_mode(blend(8, 0, 0)) == 0);  // multiply: not faded
    assert(soft_mode(blend(0, 0, 2)) == 0);
    assert(soft_mode(blend(4, 1, 5)) == 0);  // src - dst
    assert(soft_mode(blend(4, 2, 5)) == 0);  // min
    assert(soft_program(1, 0) && soft_program(3, 0) && !soft_program(0, 0) && !soft_program(2, 4));
    // the fade: 0 at contact, 1 from kSoftFadeDistance in front of the scene, 1 against the sky
    const float n = 10.0f, f = 100000.0f;
    auto depth_of = [&](float z) { return (f - n * f / z) / (f - n); };  // inverse of soft_viewz
    assert(near(soft_viewz(depth_of(500.0f), n, f), 500.0f, 0.5f));
    assert(soft_fade(depth_of(500.0f), depth_of(500.0f), n, f) == 0.0f);
    assert(near(soft_fade(depth_of(500.0f), depth_of(500.0f - 0.5f * kSoftFadeDistance), n, f), 0.5f, 0.02f));
    assert(soft_fade(depth_of(500.0f), depth_of(400.0f), n, f) == 1.0f);
    assert(soft_fade(1.0f, depth_of(400.0f), n, f) == 1.0f);
    assert(soft_fade(depth_of(400.0f), depth_of(500.0f), n, f) == 0.0f);  // behind (the depth test drops it anyway)
    // an effect lying on the surface keeps its look; a billboard through it fades
    assert(soft_flat_keep(0.0f, 0.0f) == 1.0f && soft_flat_keep(0.0f, kSoftFlatBelow) == 1.0f);
    assert(soft_flat_keep(0.25f, kSoftFlatAbove) == 0.25f && soft_flat_keep(0.25f, 0.005f) == 0.25f);
    const float mid = soft_flat_keep(0.0f, 0.5f * (kSoftFlatBelow + kSoftFlatAbove));
    assert(mid > 0.0f && mid < 1.0f && kSoftFlatBelow < kSoftFlatAbove);
    float p[4];
    soft_params(n, f, 2, p);
    assert(p[0] == n && p[1] == f && near(p[2] * kSoftFadeDistance, 1.0f) && p[3] == 2.0f);
    // the MSL rewrite: parameters after the stage input, the fade before every return
    const std::string msl = "fragment FragmentOut main0(FragmentIn in [[stage_in]], float2 pointCoord [[point_coord]]) {\r\n"
                            "FragmentOut out;\r\nout.passPixelColor0 = float4(1.0);\r\nif (in.position.x > 4.0) return out;\r\nreturn out;\r\n}\r\n";
    std::string src = msl;
    assert(add_soft_fade(src) && src != msl);
    assert(src.find("FragmentIn in [[stage_in]], depth2d<float> gsSoftDepth [[texture(30)]], constant float4& gsSoft [[buffer(29)]]") !=
           std::string::npos);
    size_t fades = 0;
    for (size_t at = src.find("out.passPixelColor0 *="); at != std::string::npos; at = src.find("out.passPixelColor0 *=", at + 1)) fades++;
    assert(fades == 2);
    std::string taken = msl;
    taken.insert(taken.find('{'), " texture2d<float> tex9 [[texture(30)]]");
    const std::string before = taken;
    assert(!add_soft_fade(taken) && taken == before);  // index in use: untouched
    std::string noOut = "fragment void main0(FragmentIn in [[stage_in]]) { return; }";
    assert(!add_soft_fade(noOut));
}

// the realistic sea (great_sea_sea_ocean.h): the switch, the row, the wave set's seamless wraps, the shader text
static void sea_ocean() {
    assert(ocean_mode(nullptr).strength == 0.0f && !ocean_mode("").split);
    assert(ocean_mode("1").strength == 1.0f && ocean_mode("0.5").strength == 0.5f && ocean_mode("7").strength == 1.0f);
    assert(ocean_mode("junk").strength == 0.0f && ocean_mode("nan").strength == 0.0f);
    assert(ocean_mode("split").split && ocean_mode("split").strength == 1.0f);
    SeaInputs in;
    float row[4];
    build_sea_ocean(in, row, OceanMode{1.0f, true});
    assert(row[3] == 0.0f && row[2] == 1.0f);  // no camera: off (the ocean needs the world position)
    in.camValid = true;
    build_sea_ocean(in, row, OceanMode{NAN, false});
    assert(row[3] == 0.0f && row[2] == 0.0f);
    build_sea_ocean(in, row, OceanMode{1.0f, false});
    assert(row[3] == 1.0f);
    const float tau = 6.28318531f;
    float prevLen = 1e9f;
    for (const OceanWave& w : ocean_waves()) {
        // whole crests per sea period in x and z, whole cycles per clock wrap: no seam at either wrap
        const float nx = w.kx * kSeaPeriod / tau, nz = w.kz * kSeaPeriod / tau, cyc = w.omega * kSeaTimeWrap / tau;
        assert(near(nx, std::round(nx), 1e-3f) && near(nz, std::round(nz), 1e-3f) && (nx != 0.0f || nz != 0.0f));
        assert(near(cyc, std::round(cyc), 1e-3f) && cyc >= 1.0f);
        // deep-water speed within the rounding of one cycle per wrap
        const float k = std::sqrt(w.kx * w.kx + w.kz * w.kz);
        assert(std::fabs(w.omega - std::sqrt(kOceanGravity * k)) <= tau / kSeaTimeWrap * 0.5f + 1e-4f);
        assert(w.length < prevLen && w.length > 300.0f && w.steep > 0.0f && w.steep < 0.1f);
        prevLen = w.length;
    }
    prevLen = 1e9f;
    for (const OceanOctave& o : ocean_octaves()) {
        // the lattice M x P x n / period shifts by whole multiples of n when P moves a period: seamless;
        // the drift covers whole periods per clock wrap
        assert(o.n >= 1.0f && o.n == std::round(o.n) && o.m[0] * o.m[3] - o.m[1] * o.m[2] > 0);
        for (float d : o.drift) assert(near(d * kSeaTimeWrap / o.n, std::round(d * kSeaTimeWrap / o.n), 1e-3f));
        assert(o.drift[0] != 0.0f || o.drift[1] != 0.0f);
        assert(o.length < prevLen && o.length > 2.0f && o.steep > 0.0f && o.steep < 0.2f);
        prevLen = o.length;
    }
    assert(ocean_octaves().front().length > 200.0f && ocean_octaves().back().length < 6.0f);
    in.center[2] = 1.0f;
    SeaUniforms u;
    build_sea(in, u);
    assert(u.s[12][3] == std::min(ocean_mode_env().strength, 1.0f));
    const std::string lines = ocean_wave_lines();
    assert(std::count(lines.begin(), lines.end(), '\n') == kOceanWaves + kOceanOctaves);
    assert(std::strstr(sea_shader(), "vec4 s12;") && std::strstr(sea_shader(), "vec3 gs_sea_ocean(") &&
           std::strstr(sea_shader(), "acc += gso_wave(") && std::strstr(sea_shader(), "acc += gso_oct(") && std::strstr(sea_shader(), "c = gs_sea_ocean("));
    std::printf("sea ocean: switch, row, %d seamless swells and %d ripple octaves (%.0f .. %.1f units), shader text\n",
                kOceanWaves, kOceanOctaves, double(ocean_octaves().front().length), double(ocean_octaves().back().length));
}

int main() {
    soft_particles();
    sea_wake();
    sea_weather_row();
    sea_glint_row();
    sea_waves();
    sea_reflect();
    sea_shore();
    sky_and_air();
    sea_block();
    materials();
    character_lighting();
    jewel();
    shadows();
    wind();
    world_materials();
    cinema();
    sea_ocean();
    colour_conversions();
    shoulder_curve();
    grade_guarantees();
    profiles_and_blending();
    smoothing();
    presets_and_modes();
    stages();
    uniforms_and_geometry();
    shader_source();
    std::puts("great_sea: ok");
    return 0;
}
