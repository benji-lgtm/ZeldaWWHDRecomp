// Combat mods: the rules (combat_policy.h). No game files.
#include "mods/combat_policy.h"
#include <cassert>
#include <cmath>

using namespace mods::combat;

int main() {
    constexpr uint32_t kWait = 0x04, kAtnWait = 0x08, kCutA = 0x41, kSpin = 0x55, kJumpCut = 0x5B;
    // ---- flurry rush: a dodge that begins while (or just after) the parry prompt shows, locked on ----
    Flurry f;
    assert(!flurry_step(f, 100, kAtnWait, false, true, false));
    assert(!flurry_step(f, 101, kAtnWait, true, true, false));  // prompt seen
    assert(flurry_step(f, 104, kProcSideStep, false, true, false));     // dodge 3 steps later: flurry
    assert(flurry_active(f, 104) && flurry_active(f, 104 + kFlurrySteps - 1) && !flurry_active(f, 104 + kFlurrySteps));
    assert(!flurry_step(f, 105, kProcSideStep, false, true, false));    // the same dodge does not start another
    // hits end it early
    for (uint32_t i = 0; i < kFlurryHits - 1; ++i) flurry_hit(f, 110);
    assert(flurry_active(f, 110));
    flurry_hit(f, 110);
    assert(flurry_active(f, 110) && !flurry_active(f, 111));
    // cooldown: no new flurry at once
    assert(!flurry_step(f, 112, kAtnWait, true, true, false));
    assert(!flurry_step(f, 113, kProcBackJump, false, true, false));
    // a dodge without the prompt, or too late after it, or not locked on: nothing
    Flurry g;
    assert(!flurry_step(g, 10, kProcBackJump, false, true, false));
    assert(!flurry_step(g, 11, kAtnWait, true, true, false));
    assert(!flurry_step(g, 11 + kParryGrace + 1, kProcBackJump, false, true, false));
    Flurry h;
    assert(!flurry_step(h, 10, kAtnWait, true, true, false));
    assert(!flurry_step(h, 11, kProcBackJump, false, false, false));
    // an event cancels a running flurry
    Flurry e;
    flurry_step(e, 10, kAtnWait, true, true, false);
    assert(flurry_step(e, 11, kProcBackJump, false, true, false) && flurry_active(e, 12));
    flurry_step(e, 12, kWait, false, true, true);
    assert(!flurry_active(e, 13));
    // the enemy's window: kind set, counter inside [from, to), within reach
    assert(parry_window(2, 12, 12, 25, 400, 150) && !parry_window(2, 25, 12, 25, 400, 150));
    assert(!parry_window(0, 15, 12, 25, 400, 150) && !parry_window(2, 15, 12, 25, 400, 450));
    // the world steps once in kWorldEvery
    unsigned ran = 0;
    for (uint64_t s = 50; s < 50 + 30; ++s) ran += world_runs(s, 50);
    assert(ran == 30 / kWorldEvery);

    // ---- hit-stop: longer for heavier strikes, scaled, capped; a shock only on heavy ones ----
    assert(strike(kCutA) == Strike::kLight && strike(kSpin) == Strike::kHeavy && strike(kJumpCut) == Strike::kHeavy);
    assert(strike(kWait) == Strike::kNone && attack_proc(0x58) && !attack_proc(kWait));
    assert(hit_stop_steps(Strike::kLight, 1) == 2 && hit_stop_steps(Strike::kHeavy, 1) == 5);
    assert(hit_stop_steps(Strike::kHeavy, 2) == 8 && hit_stop_steps(Strike::kLight, 0) == 0);
    assert(hit_stop_steps(Strike::kLight, 0.1f) == 1 && hit_stop_steps(Strike::kNone, 1) == 0);
    assert(shake_power(Strike::kLight, 1) == 0 && shake_power(Strike::kHeavy, 1) == 3 && shake_power(Strike::kHeavy, 0) == 0);
    assert(clamp_strength(NAN) == 1.f && clamp_strength(5) == 2 && clamp_strength(-1) == 0);

    // ---- weapon durability: factor times as many hits, 0 never ----
    assert(clamp_durability(0) == 0 && clamp_durability(0.4f) == 0 && clamp_durability(0.6f) == 1 && clamp_durability(99) == 10);
    Wear w;
    unsigned counted = 0;
    for (int i = 0; i < 30; ++i) counted += wear_counts(w, 3);
    assert(counted == 10);
    Wear never;
    for (int i = 0; i < 30; ++i) assert(!wear_counts(never, 0));
    Wear same;
    for (int i = 0; i < 5; ++i) assert(wear_counts(same, 1));

    // ---- shield parry: the guard within kParryLead of the blow; the third guard in a second breaks it ----
    assert(parry_timing(2, 20, 12, 25, 400, 100) && parry_timing(2, 25.5f, 12, 25, 400, 100));
    assert(parry_early(2, 13, 12, 25, 400, 100) && !parry_early(2, 20, 12, 25, 400, 100) && !parry_early(2, 11, 12, 25, 400, 100));
    assert(!parry_early(2, 13, 12, 25, 400, 500) && !parry_early(0, 13, 12, 25, 400, 100));
    assert(!parry_timing(2, 13, 12, 25, 400, 100) && !parry_timing(2, 22, 12, 25, 400, 500) && !parry_timing(0, 22, 12, 25, 400, 100));
    assert(guard_raised(0x0C, 0) && guard_raised(0x08, 22) && !guard_raised(0x08, 3) && !guard_raised(0x6D, 0));
    GuardMash m;
    assert(!guard_mashed(m, 100) && !guard_mashed(m, 110) && guard_mashed(m, 120));  // three in 20 steps
    assert(!guard_mashed(m, 125));                                                   // the count starts again
    GuardMash slow;
    assert(!guard_mashed(slow, 100) && !guard_mashed(slow, 120) && !guard_mashed(slow, 140) && !guard_mashed(slow, 160));
    // ---- stolen weapons break ----
    assert(weapon_swing(0x4B) && weapon_swing(0x4F) && weapon_swing(0x5A) && !weapon_swing(0x50) && !weapon_swing(0x41));
    assert(weapon_hits(0) == 8 && weapon_hits(1) == 15 && weapon_hits(2) == 15);

    // ---- grapple pull: toward Link at kPullSpeed a step, stopping kPullStop away ----
    float x = 0, z = 0;
    int steps = 0;
    while (!pull_step(x, z, 400, 0)) ++steps;
    assert(steps < 10 && std::fabs(x - (400 - kPullStop)) < 0.1f && z == 0);
    // the hook catches a pullable enemy it reaches, not while spinning by Link
    assert(pullable(0x0BD) && pullable(0x0D7) && !pullable(0x0BC) && !pullable(0x0BF));
    assert(flying(0x0D7) && !flying(0x0BD));
    assert(hook_catches(300, 100, 0, 320, 0, 10, 0, 0) && !hook_catches(60, 100, 0, 50, 0, 0, 0, 0));
    assert(!hook_catches(300, 100, 0, 500, 0, 0, 0, 0));
    float nx = 0, nz = 0;
    assert(pull_step(nx, nz, 50, 0) && nx == 0);  // already close: stays
    {  // the Deku Leaf aims bombs
        float wx = 10, wz = 0;
        assert(aim_gust(wx, wz, 0, 0, 500, 300) && wx > 25 && wz > 15 && std::fabs(std::sqrt(wx * wx + wz * wz) - kGustSpeed) < 0.01f);
        wx = 50; wz = 0;
        assert(aim_gust(wx, wz, 0, 0, 0, -800 * 0.5f) == false);  // 90 degrees off the push
        assert(aim_gust(wx, wz, 0, 0, 2000, 0) == false);         // beyond reach
        assert(aim_gust(wx, wz, 0, 0, 800, 100) && wx > 49);       // a faster push keeps its speed
        float sx = 0.2f, sz = 0;
        assert(!aim_gust(sx, sz, 0, 0, 100, 0));                    // no push, no aim
        wx = 0; wz = 50;
        assert(!aim_gust(wx, wz, 0, 0, 300, 100) && aim_gust(wx, wz, 0, 0, 300, 100, 0.f));  // 72 degrees: ahead only
    }
    return 0;
}
