// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer: settings and the per-frame scene state shared by the Metal and Vulkan passes
// (great_sea.h; docs/great-sea-renderer/spec.md).
#include "great_sea.h"
#include "great_sea_soft.h"
#include "renderer.h"
#include "../cloud_proto.h"
#include "runtime.h"
#include "guest_addr.h"  // [sea: wake]

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace great_sea {
namespace {

int env_int(const char* name, int def) {
    const char* e = std::getenv(name);
    return e && *e ? std::atoi(e) : def;
}
Mode env_mode(bool& set) {
    Mode m = Mode::Vanilla;
    set = parse_mode(std::getenv("WWHD_GREAT_SEA"), m);
    return m;
}

std::atomic<int> g_mode{[] {
    bool set = false;
    return int(env_mode(set));
}()};
std::atomic<int> g_preset{std::clamp(env_int("WWHD_GREAT_SEA_PRESET", int(Preset::Balanced)), 0, kPresetCount - 2)};
std::atomic<float> g_atmosphere{1.0f}, g_ocean{1.0f}, g_grade{1.0f}, g_bloom{1.0f}, g_characters{1.0f}, g_shadows{1.0f};
std::atomic<int> g_debug{std::clamp(env_int("WWHD_GREAT_SEA_DEBUG", 0), 0, int(Debug::Count) - 1)};
std::atomic<int> g_forced{[] {
    ProfileId p;
    return parse_profile(std::getenv("WWHD_GREAT_SEA_PROFILE"), p) ? int(p) : -1;
}()};
std::atomic<int> g_scene_class{int(SceneClass::Unknown)};  // game thread -> render thread
std::atomic<float> g_bloom_scale{1.0f};
std::atomic<float> g_shown[kProfiles] = {};  // the blended weights, for the Settings window
std::atomic<bool> g_shown_valid{false};

const bool g_preset_env = std::getenv("WWHD_GREAT_SEA_PRESET") != nullptr;
const bool g_init_controls = [] {
    const Controls c = preset_controls(Preset(g_preset.load()));
    g_atmosphere = c.atmosphere, g_ocean = c.ocean, g_grade = c.grade, g_bloom = c.bloom, g_characters = c.characters,
    g_shadows = c.shadows;
    return true;
}();

// ---- render thread only
struct RenderState {
    Camera cam;
    uint64_t camSeq = 0, usedCamSeq = 0;
    uint64_t lastFrame = ~0ull;
    bool skySeen = false;  // since the last scene
    float daylight = 1, warmth = 0, cloudStrength = 0;
    float fog[3] = {0, 0, 0};
    float sun[3] = {0, 1, 0};  // world direction towards the game's sun (sky_frame.h)
    bool sunValid = false;
    SkyUniforms sky{};
    SeaInputs sea;  // the frame's sea block inputs (great_sea_sea.h)
    Weights smoothed;
    bool haveSmoothed = false;
    std::chrono::steady_clock::time_point last{};
    uint32_t seed = 0;
    uint64_t passes = 0;
} R;

std::atomic<uint64_t> g_time_ns{0}, g_time_n{0};
std::atomic<float> g_cam_near{0.0f}, g_cam_far{0.0f};  // soft particles (great_sea_soft.h): read by draw threads

}  // namespace

Mode mode() { return Mode(g_mode.load(std::memory_order_relaxed)); }
bool mode_env_override() {
    bool set = false;
    env_mode(set);
    return set;
}
void set_mode(Mode m) {
    if (mode_env_override()) return;
    const int v = std::clamp(int(m), 0, kModeCount - 1);
    if (g_mode.exchange(v) != v) LOG("[greatsea] renderer mode: %s", mode_name(Mode(v)));
}
Preset preset() { return Preset(g_preset.load(std::memory_order_relaxed)); }
void set_preset(Preset p) {
    if (g_preset_env) return;
    const int v = std::clamp(int(p), 0, kPresetCount - 1);
    g_preset.store(v);
    if (Preset(v) == Preset::Custom) return;
    const Controls c = preset_controls(Preset(v));
    g_atmosphere = c.atmosphere, g_ocean = c.ocean, g_grade = c.grade, g_bloom = c.bloom, g_characters = c.characters,
    g_shadows = c.shadows;
}
Controls controls() {
    Controls c;
    c.atmosphere = g_atmosphere.load(std::memory_order_relaxed);
    c.ocean = g_ocean.load(std::memory_order_relaxed);
    c.grade = g_grade.load(std::memory_order_relaxed);
    c.bloom = g_bloom.load(std::memory_order_relaxed);
    c.characters = g_characters.load(std::memory_order_relaxed);
    c.shadows = g_shadows.load(std::memory_order_relaxed);
    return c;
}
void set_controls(const Controls& in) {
    const Controls c = clamp(in);
    g_atmosphere = c.atmosphere, g_ocean = c.ocean, g_grade = c.grade, g_bloom = c.bloom, g_characters = c.characters,
    g_shadows = c.shadows;
    g_preset.store(int(match_preset(c)));
}
Debug debug() { return Debug(g_debug.load(std::memory_order_relaxed)); }
void set_debug(Debug d) { g_debug.store(std::clamp(int(d), 0, int(Debug::Count) - 1)); }
int forced_profile() { return g_forced.load(std::memory_order_relaxed); }
void set_forced_profile(int id) { g_forced.store(id < 0 || id >= kProfiles ? -1 : id); }
bool scene_pass_active() { return mode() == Mode::GreatSea; }
// WWHD_GREAT_SEA_TAGS=0: no material tags (the pass as before the material work), for comparisons
static const bool g_tags_allowed = [] { const char* e = std::getenv("WWHD_GREAT_SEA_TAGS"); return !e || std::strcmp(e, "0"); }();
static std::atomic<uint32_t> g_scene_target{0};
bool tags_active() { return g_tags_allowed && scene_pass_active(); }
void set_scene_target(uint32_t addr) { g_scene_target.store(addr, std::memory_order_relaxed); }
uint32_t scene_target() { return g_scene_target.load(std::memory_order_relaxed); }

void apply_enhanced_defaults() {
    render::set_aniso(true);
    render::set_ao_mode(2);  // centre + noise fix
    render::set_full_light(true);
    LOG("[greatsea] existing enhancements set to their recommended values (16x AF, AO centre + noise fix, full-size torchlight)");
}

void set_stage(const char* name) { g_scene_class.store(int(classify_stage(name)), std::memory_order_relaxed); }

void on_camera(const uint32_t* words, uint32_t n) {
    if (!scene_pass_active() || n < 13) return;
    float v[13];
    std::memcpy(v, words, sizeof v);
    Camera c;
    for (int i = 0; i < 3; i++) c.eye[i] = v[i], c.center[i] = v[3 + i], c.up[i] = v[6 + i];
    c.fovyDeg = v[9], c.znear = v[10], c.zfar = v[11], c.tanY = v[12];
    c.valid = std::isfinite(c.znear) && std::isfinite(c.zfar) && c.znear > 0 && c.zfar > c.znear && c.tanY > 0;
    R.cam = c;
    R.camSeq++;
    g_cam_near.store(c.valid ? c.znear : 0.0f, std::memory_order_relaxed);
    g_cam_far.store(c.valid ? c.zfar : 0.0f, std::memory_order_relaxed);
}
bool camera_depth_range(float& znear, float& zfar) {
    znear = g_cam_near.load(std::memory_order_relaxed);
    zfar = g_cam_far.load(std::memory_order_relaxed);
    return znear > 0.0f && zfar > znear;
}

void on_sky(uint32_t seq) {
    if (!scene_pass_active() || !seq) return;
    const cloud_proto::Snapshot* s = cloud_proto::snapshot(seq);
    if (!s) return;
    sky::SkyFrame sf;
    cloud_proto::sky_frame(*s, 16.0f / 9.0f, 0.0f, sf);
    R.skySeen = true;
    R.daylight = sf.sun[3];
    R.warmth = sf.lit[3];
    R.cloudStrength = s->strength;
    for (int i = 0; i < 3; i++) R.sun[i] = sf.sun[i];
    R.sunValid = s->sunVisible != 0;
    for (int i = 0; i < 3; i++) R.sea.moon[i] = s->moonPos[i] - s->eye[i];  // [sea: moon] mMoonPos (cloud_proto.cpp), as cloud_scene.cpp reads it
    for (int i = 0; i < 3; i++) R.fog[i] = std::clamp(s->fogColor[i], 0.0f, 1.0f);
}

bool frame_uniforms(uint64_t frame, uint32_t guestW, uint32_t guestH, uint32_t pixelW, uint32_t pixelH, bool depthValid,
                    bool linearInput, bool tagsWritten, Uniforms& out) {
    if (!scene_pass_active()) {
        g_bloom_scale.store(1.0f, std::memory_order_relaxed);
        g_shown_valid.store(false, std::memory_order_relaxed);
        R.haveSmoothed = false;
        return false;
    }
    if (frame == R.lastFrame || !is_tv_scene(guestW, guestH) || !pixelW || !pixelH) return false;
    // a 3D camera drew this frame (menus and the title screen have none: no treatment)
    if (!R.cam.valid || R.camSeq == R.usedCamSeq) return false;
    R.lastFrame = frame;
    R.usedCamSeq = R.camSeq;
    const bool outdoors = R.skySeen;
    R.skySeen = false;
    const bool sunNow = outdoors && R.sunValid;
    R.sunValid = false;

    const int forced = forced_profile();
    const SceneClass sc = SceneClass(g_scene_class.load(std::memory_order_relaxed));
    const Weights target = forced >= 0 ? single(ProfileId(forced)) : scene_weights(sc, outdoors, R.daylight, R.warmth, R.cloudStrength);
    const auto now = std::chrono::steady_clock::now();
    const float dt = R.haveSmoothed ? std::chrono::duration<float>(now - R.last).count() : 1e9f;
    R.last = now;
    R.smoothed = R.haveSmoothed ? approach(R.smoothed, target, dt, kProfileTau) : target;
    R.haveSmoothed = true;
    const Profile p = blend(R.smoothed);

    FrameInputs in;
    in.cam = R.cam;
    in.aspect = float(pixelW) / float(pixelH);
    in.depthValid = depthValid;
    in.linearInput = linearInput;
    in.tags = tagsWritten && tags_active();
    in.outdoors = outdoors;
    for (int i = 0; i < 3; i++) in.gameFog[i] = R.fog[i];
    in.controls = controls();
    in.debug = debug();
    in.seed = ++R.seed;
    build_uniforms(p, in, out);

    SkyInputs si;
    for (int i = 0; i < 3; i++) si.eye[i] = R.cam.eye[i], si.center[i] = R.cam.center[i], si.up[i] = R.cam.up[i], si.fogLinear[i] = out.v[2][i];
    si.tanY = R.cam.tanY, si.aspect = in.aspect;
    static float forcedSun[3];
    static const bool sunForced = parse_sun(std::getenv("WWHD_GREAT_SEA_SUN"), forcedSun);
    si.sunValid = sunNow || sunForced;
    for (int i = 0; i < 3; i++) si.sun[i] = sunForced ? forcedSun[i] : R.sun[i];
    // outdoors: the blended profile's light (a frozen profile previews its own time of day)
    const float w = std::max(R.smoothed.w[int(ProfileId::Day)], 0.0f), ws = std::max(R.smoothed.w[int(ProfileId::Sunset)], 0.0f),
                wn = std::max(R.smoothed.w[int(ProfileId::Night)], 0.0f), wt = std::max(R.smoothed.w[int(ProfileId::Storm)], 0.0f);
    const float sum4 = w + ws + wn + wt;
    si.daylight = sum4 > 0 ? (w + ws + wt) / sum4 : 1.0f;
    si.warmth = w + ws > 0 ? ws / (w + ws) : 0.0f;
    si.storm = sum4 > 0 ? wt / sum4 : 0.0f;
    si.atmosphere = in.controls.atmosphere;
    si.outdoors = (outdoors || forced >= 0) && sum4 > 0;  // (a dungeon under a sky: no outdoor weight, no sky treatment)
    si.depth = out.v[2][3] > 0;
    build_sky(si, R.sky);
    SeaInputs& sea = R.sea;
    for (int i = 0; i < 3; i++) sea.eye[i] = R.cam.eye[i], sea.center[i] = R.cam.center[i], sea.up[i] = R.cam.up[i], sea.sun[i] = R.sun[i];
    sea.camValid = R.cam.valid;
    sea.sunVisible = sunNow && forced < 0;  // a frozen profile (night preview) gets no sun
    sea.daylight = forced >= 0 ? (forced == int(ProfileId::Day) || forced == int(ProfileId::Sunset) ? 1.0f : 0.0f) : R.daylight;
    sea.warmth = forced >= 0 ? (forced == int(ProfileId::Sunset) ? 1.0f : 0.0f) : R.warmth;
    sea.storm = forced >= 0 ? (forced == int(ProfileId::Storm) ? 1.0f : 0.0f) : storm_amount(R.cloudStrength);
    // developer switch WWHD_GREAT_SEA_SUN_AHEAD=<elevation degrees>: the sun straight ahead of the camera (sun path previews)
    static const char* sunEnv = std::getenv("WWHD_GREAT_SEA_SUN_AHEAD");
    if (sunEnv && *sunEnv && sea.daylight > 0) {
        const float e = std::strtof(sunEnv, nullptr) * 3.14159265f / 180.0f;
        const float fx = R.cam.center[0] - R.cam.eye[0], fz = R.cam.center[2] - R.cam.eye[2], fl = std::sqrt(fx * fx + fz * fz);
        if (fl > 1e-3f && std::isfinite(e)) {
            sea.sun[0] = fx / fl * std::cos(e), sea.sun[1] = std::sin(e), sea.sun[2] = fz / fl * std::cos(e);
            sea.sunVisible = true;
        }
    }
    static const auto t0 = std::chrono::steady_clock::now();
    sea.seconds = std::fmod(std::chrono::duration<double>(now - t0).count(), double(kSeaTimeWrap));
    // [sea: moon] the moon's direction for moonlight on the water (great_sea_sea_glint.h): sea.moon, sea.moonVisible
    sea.moonVisible = outdoors && sea.moon[1] > 0.05f * std::sqrt(sea.moon[0] * sea.moon[0] + sea.moon[1] * sea.moon[1] + sea.moon[2] * sea.moon[2]);  // above the horizon (moon set in on_sky)
    // developer switch WWHD_GREAT_SEA_MOON_AHEAD=<elevation degrees>: the moon straight ahead (moon path previews)
    static const char* moonEnv = std::getenv("WWHD_GREAT_SEA_MOON_AHEAD");
    if (moonEnv && *moonEnv && outdoors) {
        const float e = std::strtof(moonEnv, nullptr) * 3.14159265f / 180.0f;
        const float fx = R.cam.center[0] - R.cam.eye[0], fz = R.cam.center[2] - R.cam.eye[2], fl = std::sqrt(fx * fx + fz * fz);
        if (fl > 1e-3f && std::isfinite(e)) {
            sea.moon[0] = fx / fl * std::cos(e), sea.moon[1] = std::sin(e), sea.moon[2] = fz / fl * std::cos(e);
            sea.moonVisible = true;
        }
    }
    // [sea: rain] how hard it rains (great_sea_sea_weather.h): sea.rain. The game's rain count is not in the cloud
    // snapshot (and the code base reads env +0xA44 two ways), so: rain with the heavy storm (storm 0.6 .. 1)
    sea.rain = std::clamp((sea.storm - 0.6f) / 0.4f, 0.0f, 1.0f);
    // [sea: wake] the boat for its foam trail (great_sea_sea_wake.h): dComIfGp_getShipActor's current.pos and
    // shape_angle.y, the same reads as savestate.cpp; the speed from its motion between passes (smoothed: the
    // logic steps at 30 Hz). Read on the render thread: a race only gives one pass a stale position.
    {
        static const uint32_t shipPtr = GD(0x1046F0B0) + GI(0x5B3C);
        static float lastPos[3];
        static bool haveLast = false;
        static auto lastT = now;
        static float speed = 0;
        const uint32_t ship = ld32(shipPtr);
        bool ok = ship >= mem::kMem2Start && ship + 0x400 < mem::kMem2End;
        float pos[3] = {0, 0, 0};
        for (int i = 0; ok && i < 3; i++) {
            const uint32_t w = ld32(ship + 0x314 + 4 * i);  // fopAc_ac_c current.pos
            std::memcpy(&pos[i], &w, 4);
            ok = std::isfinite(pos[i]) && std::fabs(pos[i]) < 1e6f;
        }
        const float dt = std::chrono::duration<float>(now - lastT).count();
        lastT = now;
        if (ok && haveLast && dt > 0 && dt < 0.5f) {
            const float v = std::hypot(pos[0] - lastPos[0], pos[2] - lastPos[2]) / dt;
            speed += (std::min(v, 4000.0f) - speed) * std::min(dt / 0.3f, 1.0f);
        } else speed = 0;
        haveLast = ok;
        for (int i = 0; i < 3; i++) lastPos[i] = sea.ship[i] = pos[i];
        sea.shipValid = ok;
        sea.shipYaw = ok ? float(int16_t(ld16(ship + 0x32A))) * (3.14159265f / 32768.0f) : 0.0f;  // shape_angle.y
        sea.shipSpeed = ok ? speed : 0.0f;
        static const bool wakeLog = std::getenv("WWHD_GREAT_SEA_LOG") != nullptr;
        if (wakeLog && R.passes % 300 == 0)
            LOG("[greatsea] wake: boat %s at %.0f %.0f %.0f, heading %.2f rad, speed %.0f/s", ok ? "seen" : "none", pos[0], pos[1], pos[2],
                sea.shipYaw, sea.shipSpeed);
    }

    g_bloom_scale.store(p.bloom * in.controls.bloom, std::memory_order_relaxed);
    float sum = 0;
    for (float w : R.smoothed.w) sum += std::max(w, 0.0f);
    for (int i = 0; i < kProfiles; i++) g_shown[i].store(sum > 0 ? std::max(R.smoothed.w[i], 0.0f) / sum : 0.0f, std::memory_order_relaxed);
    g_shown_valid.store(true, std::memory_order_relaxed);

    static const bool logOn = std::getenv("WWHD_GREAT_SEA_LOG") != nullptr;
    if (R.passes++ == 0 || (logOn && R.passes % 300 == 0)) {
        char d[128];
        describe(d, sizeof d);
        LOG("[greatsea] pass %llu: %ux%u (guest %ux%u), %s, depth %s, camera near %.1f far %.0f tanY %.3f, cloud strength %.3f, "
            "daylight %.2f warmth %.2f, stage class %d, profile %s, %s input, sun %s dir %.2f %.2f %.2f uv %.2f %.2f shafts %.3f, view %.2f %.2f %.2f",
            (unsigned long long)R.passes, pixelW, pixelH, guestW, guestH, outdoors ? "outdoors" : "no sky", depthValid ? "yes" : "no",
            R.cam.znear, R.cam.zfar, R.cam.tanY, R.cloudStrength, R.daylight, R.warmth, int(sc), d, linearInput ? "linear" : "display-encoded",
            si.sunValid ? (sunForced ? "forced" : "game") : "none", si.sun[0], si.sun[1], si.sun[2], R.sky.v[0][0], R.sky.v[0][1], R.sky.v[0][2],
            R.cam.center[0] - R.cam.eye[0], R.cam.center[1] - R.cam.eye[1], R.cam.center[2] - R.cam.eye[2]);
    }
    return true;
}

const SkyUniforms& sky_uniforms() { return R.sky; }
// the cinematic camera's subjects (great_sea_cinema.h): the event's actors, resolved on the game thread, read per pass
namespace {
std::mutex g_subjects_mu;
float g_subject[kCinemaSubjects][3] = {};
int g_subjects = 0;
bool g_cinema_hold = false;
}
void cinema_subjects_frame(Cpu* c) {
    // dEvt_control_c (play + 0x51D0): +0xC2 mMode (1: a conversation), +0xC4 mPt1, +0xC8 mPt2, +0xCC mPtT (the
    // talk partner, dComIfGp_event_getTalkPartner; story_actors.cpp reads it too)
    const uint32_t play = GD(0x1046F0B0);
    const uint8_t mode = ld8(play + 0x5292);
    static uint32_t ids[kCinemaSubjects] = {}, actors[kCinemaSubjects] = {};
    float pos[kCinemaSubjects][3];
    int n = 0;
    bool partner = false;
    const uint32_t want[kCinemaSubjects] = {ld32(play + 0x529C), ld32(play + 0x5294), ld32(play + 0x5298)};
    for (int i = 0; i < kCinemaSubjects && mode; i++) {
        const uint32_t id = want[i];
        auto live = [&](uint32_t a) { return (a & 3) == 0 && a >= mem::kMem2Start && a <= mem::kMem2End - 0x400 && ld32(a + 4) == id; };
        if (!id || id == 0xFFFFFFFFu) continue;
        if (ids[i] != id || !live(actors[i])) {  // fopAcM_SearchByID only when the actor changes: a lookup, nothing else
            const Cpu saved = *c;
            const uint32_t out = c->r[1] - 0x30;
            st32(out, 0);
            guest_call(c, GC(0x025D54C4), {id, out});
            ids[i] = id, actors[i] = ld32(out);
            *c = saved;
        }
        if (!live(actors[i])) continue;
        for (int k = 0; k < 3; k++) {  // fopAc_ac_c eyePos
            const uint32_t w = ld32(actors[i] + 0x37C + 4 * k);
            std::memcpy(&pos[n][k], &w, 4);
        }
        if (!std::isfinite(pos[n][0] + pos[n][1] + pos[n][2])) continue;
        partner |= i == 0;
        n++;
    }
    std::lock_guard<std::mutex> lock(g_subjects_mu);
    std::memcpy(g_subject, pos, sizeof(float) * 3 * n);
    g_subjects = n;
    g_cinema_hold = mode == 1 && !partner;  // shortcut: mode 1 read as a conversation (GameCube dEvtMode_TALK_e)
}
// the cinematic camera (great_sea_cinema.h): eased once per frame towards whether an event runs
// (dComIfGp_event_runCheck: the play state's event mode, as savestate.cpp and the mods read it)
static void step_cinema_frame() {
    static CinemaState state;
    static auto last = std::chrono::steady_clock::now();
    static const bool letterbox = letterbox_wanted(std::getenv("WWHD_GREAT_SEA_LETTERBOX"));
    const auto now = std::chrono::steady_clock::now();
    const float dt = std::chrono::duration<float>(now - last).count();
    last = now;
    // WWHD_GREAT_SEA_CINEMA_FORCE=1: as if an event ran (captures and tuning without starting one)
    static const bool force = env_int("WWHD_GREAT_SEA_CINEMA_FORCE", 0) != 0;
    const bool event = force || ld8(GD(0x1046F0B0) + 0x5292) != 0;
    step_cinema(state, event, letterbox, dt);
    R.sea.cinema = state.amount, R.sea.bars = state.bars;
    std::lock_guard<std::mutex> lock(g_subjects_mu);
    std::memcpy(R.sea.subject, g_subject, sizeof g_subject);
    R.sea.subjects = force ? 0 : g_subjects;
    R.sea.cinemaHold = !force && g_cinema_hold;
}
void frame_sea(SeaUniforms& out) {
    step_cinema_frame();
    build_sea(R.sea, out);
}

float bloom_scale() { return scene_pass_active() ? g_bloom_scale.load(std::memory_order_relaxed) : 1.0f; }

void describe(char* out, size_t size) {
    if (!size) return;
    out[0] = 0;
    if (!scene_pass_active() || !g_shown_valid.load(std::memory_order_relaxed)) return;
    size_t n = 0;
    for (int i = 0; i < kProfiles && n + 1 < size; i++) {
        const float w = g_shown[i].load(std::memory_order_relaxed);
        if (w < 0.01f) continue;
        const int k = std::snprintf(out + n, size - n, "%s%s %.0f%%", n ? ", " : "", profile_name(ProfileId(i)), w * 100.0f);
        if (k < 0) break;
        n += size_t(k);
    }
    if (forced_profile() >= 0 && n + 1 < size) std::snprintf(out + n, size - n, " (frozen)");
}

bool timing() {
    static const bool on = env_int("WWHD_GREAT_SEA_TIME", 0) != 0;
    return on;
}
void report_gpu_time(double seconds) {
    if (!(seconds > 0)) return;
    g_time_ns += uint64_t(seconds * 1e9);
    const uint64_t n = ++g_time_n;
    if (n >= 300) {
        LOG("[greatsea] GPU time: %.3f ms per pass over %llu passes", double(g_time_ns.load()) / 1e6 / double(n), (unsigned long long)n);
        g_time_ns = 0;
        g_time_n = 0;
    }
}

}  // namespace great_sea
