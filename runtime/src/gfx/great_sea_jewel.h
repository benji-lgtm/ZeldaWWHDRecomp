// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer: rupees as cut jewels (the MSL rewrite for Metal, the GLSL one for Vulkan).
//
// What the game's rupee program computes (one translated pixel shader; found with WWHD_DUMP_DRAWS and the shader
// map on a rupee drawn by the model sweep, WWHD_DSWEEP_FILTER=vlupl):
//   ramp   = tex3(Sem7.xy).xyz                        the toon ramp (the vertex light term)
//   env    = tex2(Sem6.xy).xyz                        a sphere map (Sem6.xy: the view normal's xy, 0..1)
//   colour = clamp(mix(cb1, cb0, ramp) + env * cb2)   cb0 = the rupee's lit colour, cb1 its shade, cb2 the highlight
//   out    = mix(colour, Sem2.rgb, Sem2.w)            fog; colour 1 gets the sphere map's luma (the game's glow)
// It reads plastic: one flat colour per side, a soft highlight. The rewrite keeps the game's colours and light and
// draws a cut stone instead: each facet one of three cel tones (deep and saturated, the stone's colour, pale where
// light bends back out), from the light it catches and its own variation, so the cut reads as it turns, and crisp
// white glints where the sphere map is brightest. The game draws rupees half see-through; the stone is more opaque
// (alpha 60% of the way to 1), so its colour reads deep instead of glassy. Unsaturated colours (the silver rupee) come out as polished metal.
// The program is recognised by what it is made of (its interpolants, textures, uniform count and the luma
// weights of its glow output), never by game data. The strength is the Characters control (0 = the game's look):
// the float4 at kLightBuffer on Metal (as the character light), the constant gsK on Vulkan (set_character_strength).
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include "great_sea_lighting.h"  // kLightBuffer

namespace great_sea {

// the jewel, in the GLSL/MSL common subset (MSL: "vec" spelled "float"); k: strength 0..2
inline const char* jewel_body() {
    return R"jewel(
// Great Sea jewel (great_sea_jewel.h)
vec3 gs_jewel(vec3 orig, vec3 lit, vec3 shade, vec3 ramp3, vec3 env, vec2 euv, vec4 fog, float k, int debug) {
    if (debug == 1) return vec3(euv, 0.0);
    if (debug == 2) return ramp3;
    if (debug == 3) return env;
    if (k <= 0.0) return orig;
    vec3 lw = vec3(0.2126, 0.7152, 0.0722);
    float mx = max(max(lit.x, lit.y), max(lit.z, 0.0001));
    vec3 hue = clamp(lit / mx, vec3(0.0), vec3(1.0));
    float e = clamp(dot(env, lw), 0.0, 1.0);         // how much light the facet catches (the sphere map)
    float ramp = clamp(dot(ramp3, vec3(0.3333)), 0.0, 1.0);
    // one tone per facet (a flat facet has one sphere-map coordinate: cells of it), from the light it catches and
    // its own variation, in three cel steps: deep (looking into the stone), the stone's colour, pale (light bent
    // back out through it)
    vec2 cell = floor(euv * 7.0);
    float h = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453);
    float t = clamp(0.15 + 0.75 * e * (0.5 + 0.5 * ramp) + (h - 0.5) * 0.5, 0.0, 1.0);
    float s1 = smoothstep(0.32, 0.38, t), s2 = smoothstep(0.8, 0.86, t);
    vec3 deep = hue * hue * hue * mx * 0.32;
    vec3 mid = hue * hue * mx * 0.88;
    vec3 pale = mix(hue, vec3(1.0), 0.3) * mx;
    vec3 c = mix(mix(deep, mid, s1), pale, s2);
    // glints: only the sphere map's brightest spots, crisp and white
    float g = smoothstep(0.9, 0.96, e) * (0.5 + 0.5 * ramp) * step(0.45, h);
    c = mix(c, vec3(1.0), g * 0.8);
    c = clamp(c, vec3(0.0), vec3(1.0));
    c = mix(c, fog.xyz, clamp(fog.w, 0.0, 1.0));
    return mix(orig, c, clamp(k, 0.0, 1.0));
}
)jewel";
}

inline std::string jewel_body_msl() {
    std::string s = jewel_body();
    for (size_t p = s.find("vec"); p != std::string::npos; p = s.find("vec", p + 5)) s.replace(p, 3, "float");
    return s;
}

// MSL: the rupee program with the jewel written over colour 0 before every return; false: not that program
// (source unchanged). `debug` (WWHD_GREAT_SEA_JEWEL_DEBUG): 1 the sphere-map coordinate, 2 the ramp, 3 the sphere map.
inline bool add_jewel(std::string& src, int debug = 0) {
    static const char* const needs[] = {
        "float4 passParameterSem2 ", "float4 passParameterSem6 ", "float4 passParameterSem7 ", "int4 remapped[4];",
        "texture2d<float> tex2 [[texture(0)]], sampler samplr2 [[sampler(0)]], texture2d<float> tex3 [[texture(1)]]",
        "R1f = in.passParameterSem6;", "R2f = in.passParameterSem7;", "R2f.xyz = (tex3.sample(samplr3, float2(R2f.x,R2f.y)",
        "R1f.xyz = (tex2.sample(samplr2, float2(R1f.x,R1f.y)", "0x3da7ef9e", "0x3f1c01a3", "0x3e9e00d2",
        "out.passPixelColor1 = "};
    for (const char* n : needs)
        if (src.find(n) == std::string::npos) return false;
    if (src.find("passParameterSem3 ") != std::string::npos || src.find("texture(2)") != std::string::npos) return false;
    const std::string entry = "constant SupportBuffer& supportBuffer [[buffer(0)]]", fn = "fragment FragmentOut main0(",
                      ret = "return out;";
    if (src.find(entry) == std::string::npos || src.find(fn) == std::string::npos || src.find(ret) == std::string::npos) return false;
    src.replace(src.find(entry), entry.size(), entry + ", constant float4& gsLight [[buffer(" + std::to_string(kLightBuffer) + ")]]");
    src.insert(src.find(fn), jewel_body_msl());
    const std::string jewel =
        "out.passPixelColor0.xyz = gs_jewel(out.passPixelColor0.xyz, as_type<float3>(supportBuffer.remapped[0].xyz), "
        "as_type<float3>(supportBuffer.remapped[1].xyz), tex3.sample(samplr3, in.passParameterSem7.xy, bias(supportBuffer.tex3LodBias)).xyz, "
        "tex2.sample(samplr2, in.passParameterSem6.xy, bias(supportBuffer.tex2LodBias)).xyz, in.passParameterSem6.xy, "
        "in.passParameterSem2, gsLight.x, " + std::to_string(debug) + ");\n"
        "out.passPixelColor0.w = mix(out.passPixelColor0.w, 1.0, 0.6 * clamp(gsLight.x, 0.0, 1.0));\n";
    std::string out;
    size_t at = 0;
    for (size_t p = src.find(ret); p != std::string::npos; p = src.find(ret, p + ret.size())) {
        out.append(src, at, p - at);
        out += jewel;
        at = p;
    }
    out.append(src, at, std::string::npos);
    src.swap(out);
    return true;
}

// GLSL (the Latte decompiler's text, Vulkan): the same, after the single colour-0 write; the strength is the
// constant gsK (set_character_strength); false: not that program
inline bool add_jewel_glsl(std::string& src, int debug = 0) {
    static const char* const needs[] = {
        "in vec4 passParameterSem2;", "in vec4 passParameterSem6;", "in vec4 passParameterSem7;", "textureUnitPS2", "textureUnitPS3",
        "R1f = passParameterSem6;", "R2f = passParameterSem7;", "R2f.xyz = (texture(textureUnitPS3, vec2(R2f.x,R2f.y)",
        "R1f.xyz = (texture(textureUnitPS2, vec2(R1f.x,R1f.y)", "0x3da7ef9e", "0x3f1c01a3", "0x3e9e00d2", "passPixelColor1 = "};
    for (const char* n : needs)
        if (src.find(n) == std::string::npos) return false;
    if (src.find("passParameterSem3;") != std::string::npos || src.find("textureUnitPS4") != std::string::npos ||
        src.find("textureUnitPS0") != std::string::npos || src.find("textureUnitPS1 ") != std::string::npos)
        return false;
    const std::string fn = "void main()", out0 = "\npassPixelColor0 = ";
    const size_t main = src.find(fn), body = main == std::string::npos ? main : src.find('{', main);
    const size_t write = src.find(out0);
    if (body == std::string::npos || write == std::string::npos || write < body || src.find(out0, write + 1) != std::string::npos)
        return false;
    const bool b2 = src.find("uf_tex2LodBias") != std::string::npos, b3 = src.find("uf_tex3LodBias") != std::string::npos;
    const std::string jewel = std::string("passPixelColor0.xyz = gs_jewel(passPixelColor0.xyz, intBitsToFloat(uf_remappedPS[0].xyz), "
                                          "intBitsToFloat(uf_remappedPS[1].xyz), texture(textureUnitPS3, passParameterSem7.xy") +
                              (b3 ? ", uf_tex3LodBias" : "") + ").xyz, texture(textureUnitPS2, passParameterSem6.xy" +
                              (b2 ? ", uf_tex2LodBias" : "") + ").xyz, passParameterSem6.xy, passParameterSem2, gsK, " +
                              std::to_string(debug) + ");\npassPixelColor0.w = mix(passPixelColor0.w, 1.0, 0.6 * clamp(gsK, 0.0, 1.0));\n";
    const size_t end = src.find('\n', src.find(';', write));
    if (end == std::string::npos) return false;
    src.insert(end + 1, jewel);
    src.insert(main, std::string("const float gsK = 1.0;\n") + jewel_body());
    return true;
}

// The rupee models the jewel program drew lately, by their first vertex (12 bytes): the shadow pass's draws of the
// same model are left out. By content, not address: field rupees of several kinds use several vertex buffers, and
// the shadow pass runs before the frame's colour draws, so one remembered address missed most rupee shadows.
struct RupeeModels {
    std::array<std::array<uint32_t, 3>, 8> v0{};
    int n = 0, next = 0;
    void note(const std::array<uint32_t, 3>& v) {
        for (int i = 0; i < n; ++i) if (v0[i] == v) return;
        v0[next] = v;
        next = (next + 1) % 8;
        if (n < 8) ++n;
    }
    bool has(const std::array<uint32_t, 3>& v) const {
        for (int i = 0; i < n; ++i) if (v0[i] == v) return true;
        return false;
    }
};

}  // namespace great_sea
