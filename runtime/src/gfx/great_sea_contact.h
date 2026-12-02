// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer: shadows and contact (the "Shadows & contact" control, great_sea.h Controls::shadows).
//
// What the game already has, and is left alone: its sun shadow maps (characters and props cast real shadows)
// and its own ambient occlusion, computed at 960x540 from a downsampled depth buffer (ProgramKind::OcclusionPixel;
// the port's AO modes and "Full-size occlusion depth" only fix its artefacts). That occlusion is broad and
// soft; what it lacks is the small scale: the crease where a wall, a fence post or a beam meets the ground or a
// wall has no line.
//
// What this adds, in the scene pass, on world pixels only (material tag 1: never on characters, water or sky):
// creases, concave corners (wall meets ground, under eaves, between props), found with symmetric pairs of depth
// taps: raw depth is affine in screen space on a plane, so the mean of a pair is exactly the plane's depth and a
// centre farther than that mean is in a crease (flat ground at any angle gives 0). Measured in world units (the
// taps' radius shrinks with distance), quantised into two soft bands so they read painted, faded out with
// distance, and applied as a multiply towards the sky's colour mixed with the profile's shade tint (cool by day,
// violet at sunset), never towards grey.
//
// Nothing darkens on or around characters and props (tag 3): the game draws their shadows itself, and a contact
// shade of ours under the feet doubled it (tried, removed). A pixel with a character among its taps is left as is.
//
// The functions below are in the GLSL/MSL common subset and are compiled after shader_common() (they use GS,
// gs_flags, gs_tag, gs_viewz, gs_ss). Sampling happens in each backend's main: gs_contact_radius() gives the
// tap radius in pixels (0: no taps for this pixel); the main reads the raw depths at centre +- radius *
// gs_contact_dir(i) for i = 0..3, gs_crease() measures the pairs, and only where one is in a crease the main reads
// the tags (scene alpha) at the same taps; gs_contact() turns them into the colour multiplier gs_shade applies (its
// "contact" hook). Vulkan writes no material tags yet, so there the
// radius is always 0 and nothing changes.
#pragma once

namespace great_sea {

// Sizes (in the shader): taps 40 world units out (Link is about 100 tall), faded out between view depths 2500
// and 6000, at most 70% of the way to the shade colour at strength 1.
inline const char* contact_shader() {
    return R"contact(
// ---- shadows & contact (great_sea_contact.h)
float gs_shadows(GS p) { return float(gs_flags(p) / 2048) / 100.0; }  // Controls::shadows, packed above the characters
vec2 gs_contact_dir(int i) {
    return i == 0 ? vec2(1.0, 0.0) : i == 1 ? vec2(0.0, 1.0) : i == 2 ? vec2(0.7071, 0.7071) : vec2(0.7071, -0.7071);
}
// the tap radius in pixels for this pixel (0: nothing to do: no tags, off, not world, sky, too far)
float gs_contact_radius(GS p, float depth, float alpha, float height) {
    int flags = gs_flags(p);
    if ((flags & 5) != 5 || gs_shadows(p) <= 0.0 || gs_tag(alpha) != 1 || depth >= 0.99999) return 0.0;
    float z = gs_viewz(depth, p);
    if (z > 6000.0) return 0.0;
    float r = 40.0 * height / (2.0 * p.v0.y * z);  // 40 world units at this depth
    return clamp(r, 1.5, height * 0.022);  // capped near the camera: far taps miss the texture cache
}
// the crease of each pair from depth alone: dA / dB the raw depths at centre + o and centre - o for
// o = radius * gs_contact_dir(i). The centre farther than the plane through a pair is in a crease; pairs across a
// big depth step (an object well in front of or behind this pixel, the sky) say nothing about this surface.
vec4 gs_crease(GS p, float depth, vec4 dA, vec4 dB) {
    float z = gs_viewz(depth, p);
    float R = 40.0;
    vec4 k = vec4(0.0);
    for (int i = 0; i < 4; i++) {
        float za = gs_viewz(dA[i], p);
        float zb = gs_viewz(dB[i], p);
        float w = 1.0 - gs_ss(R * 1.5, R * 3.0, max(abs(za - z), abs(zb - z)));
        float zm = gs_viewz((dA[i] + dB[i]) * 0.5, p);
        k[i] = gs_ss(R * 0.25, R * 0.9, z - zm) * w;  // gentle folds of the terrain stay clean
    }
    return k;
}
// k: gs_crease (the main reads the tags only where it is not 0: most pixels are not in a crease); tA / tB: the tags
// (scene alpha) at the same taps. Returns the colour multiplier (1 = untouched).
vec3 gs_contact(GS p, float depth, vec4 k, vec4 tA, vec4 tB) {
    float z = gs_viewz(depth, p);
    float crease = 0.0;
    for (int i = 0; i < 4; i++) {
        if (gs_tag(tA[i]) == 3 || gs_tag(tB[i]) == 3) return vec3(1.0);  // near a character: its own shadow is enough
        if (gs_tag(tA[i]) == 1 && gs_tag(tB[i]) == 1) crease += k[i];   // world pairs only (not water, sky)
    }
    float occ = clamp(crease * 0.85, 0.0, 1.0);
    // two soft bands: painted steps, not a smudge
    float band = 0.55 * gs_ss(0.12, 0.3, occ) + 0.45 * gs_ss(0.5, 0.7, occ);
    float fade = 1.0 - gs_ss(2500.0, 6000.0, z);
    float a = clamp(band * fade * min(gs_shadows(p), 2.0) * 0.9, 0.0, 0.95);
    // towards the colour of the sky light (v2: the haze, the game's fog colour outdoors) mixed with the profile's
    // shade tint (v5: cool by day, violet at sunset): shade is lit by the sky, so it takes the sky's hue, not grey
    vec3 sky = p.v2.xyz / max(max(p.v2.x, max(p.v2.y, p.v2.z)), 0.01);
    vec3 shade = clamp(mix(p.v5.xyz, sky, 0.5), vec3(0.0), vec3(1.2));
    return mix(vec3(1.0), shade * 0.42, a);
}
)contact";
}

}  // namespace great_sea
