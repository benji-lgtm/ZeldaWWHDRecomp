// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer: clean cel sun shadows (the sun shadow mask, gfx::ProgramKind::SunShadowMask; MSL for Metal,
// GLSL for Vulkan).
//
// The game's mask (one program; area_sample.h describes its gather and view rays) projects each pixel into its
// shadow cascade and takes two depth-compare taps around that point, each pushed off by a per-pixel random offset
// (a hash of the pixel's screen position, up to 0.01 x remapped[19].x in shadow-map space; the second tap 1.5x as
// far), weighted 0.8 / 0.2, into G of the 960x540 light buffer; the game's Gaussian then blurs it. The random taps
// are noise that the blur turns into soft, blocky edges, and because the hash is tied to the screen the noise
// crawls whenever the camera moves (the shimmer).
//
// Great Sea replaces the two taps with one fixed 12-tap Poisson filter of the same radius around the same point
// (recovered from the two taps: they are c + o and c + 1.5 o, so c = 3 t1 - 2 t2), the same in every pixel and
// every frame, then a cel step: a stable, clean edge whose width the Shadows control sets (0 = the game's taps,
// 1 = a crisp step, 2 = crisper). Everything else the program computes (the normal-offset bias, the far fade, the
// softness channel) is kept. Recognised by the two compare taps' exact shape; anything else: unchanged.
#pragma once
#include <cstdio>
#include <regex>
#include <string>
#include <vector>

namespace great_sea {

inline const char* shadow_pcf_body() {
    return R"pcf(
// Great Sea shadow filter (great_sea_shadows.h)
float gs_shadow_step(float sum, float k) {
    float w = max(0.5 - 0.38 * k, 0.04);  // half-width of the cel step (k 1: 0.12)
    return smoothstep(0.5 - w, 0.5 + w, sum);
}
// the blurred mask's edge steepened again (the game's Gaussian widens it by a few light-buffer texels); a far
// fade (lit + fade, towards 1) stays a gradient, only steeper; at 1 and above unchanged
float gs_shadow_restep(float g, float k) {
    if (k <= 0.0 || g >= 1.0) return g;
    float w = 0.5 / (1.0 + 2.0 * k);
    return smoothstep(0.5 - w, 0.5 + w, g);
}
)pcf";
}

// the 12 Poisson points (unit disc) in GLSL/MSL array syntax
inline const char* shadow_points(bool msl) {
    return msl ? "const float2 gsP[12] = {float2(-0.326, -0.406), float2(-0.840, -0.074), float2(-0.696, 0.457), "
                 "float2(-0.203, 0.621), float2(0.962, -0.195), float2(0.473, -0.480), float2(0.519, 0.767), "
                 "float2(0.185, -0.893), float2(0.507, 0.064), float2(0.896, 0.412), float2(-0.322, -0.933), "
                 "float2(-0.792, -0.598)};\n"
               : "const vec2 gsP[12] = vec2[12](vec2(-0.326, -0.406), vec2(-0.840, -0.074), vec2(-0.696, 0.457), "
                 "vec2(-0.203, 0.621), vec2(0.962, -0.195), vec2(0.473, -0.480), vec2(0.519, 0.767), "
                 "vec2(0.185, -0.893), vec2(0.507, 0.064), vec2(0.896, 0.412), vec2(-0.322, -0.933), "
                 "vec2(-0.792, -0.598));\n";
}

inline bool add_shadow_decls(std::string& src, bool msl);

// The rewrite (MSL when `msl`, else the Latte decompiler's GLSL). The strength is the float4 at buffer 30
// (gsShadow.x, Metal: great_sea_lighting.h kLightBuffer) or the constant gsShadowK (Vulkan, set_shadow_strength).
// False: not the mask's shape (unchanged).
inline bool add_shadow_filter(std::string& src, bool msl) {
    // the two compare taps: <dest>.x = ... tex1 ... (<reg>.x, <reg>.y, slice <reg>.z, reference <reg>.w)
    const std::regex tap = msl ? std::regex(R"((R\d+i)\.x = as_type<int>\(float4\(tex1\.sample_compare\(samplr1, float2\(as_type<float>\((R\d+i)\.x\), as_type<float>\(\2\.y\)\), uint\(rint\(as_type<float>\(\2\.z\)\)\), as_type<float>\(\2\.w\)\)\)\.x\);)")
                               : std::regex(R"((R\d+i)\.x = floatBitsToInt\(texture\(textureUnitPS1, vec4\(intBitsToFloat\((R\d+i)\.x\),intBitsToFloat\(\2\.y\),intBitsToFloat\(\2\.z\),intBitsToFloat\(\2\.w\)\)\)\);)");
    std::vector<std::smatch> taps;
    for (auto it = std::sregex_iterator(src.begin(), src.end(), tap); it != std::sregex_iterator(); ++it) taps.push_back(*it);
    if (taps.size() != 2) return false;
    // the weights 0.8 / 0.2 that combine them, and the radius uniform
    const char* r19 = msl ? "supportBuffer.remapped[19].x" : "uf_remappedPS[19].x";
    if (src.find("0x3f4ccccd") == std::string::npos || src.find("0x3e4ccccd") == std::string::npos || src.find(r19) == std::string::npos)
        return false;
    const std::string a = taps[0][1].str(), ra = taps[0][2].str(), b = taps[1][1].str(), rb = taps[1][2].str();
    const std::string f = msl ? "as_type<float>" : "intBitsToFloat", i = msl ? "as_type<int>" : "floatBitsToInt";
    const std::string v2 = msl ? "float2" : "vec2";
    std::string code;
    code = "{\n";
    code += v2 + " gsT1 = " + v2 + "(" + f + "(" + ra + ".x), " + f + "(" + ra + ".y));\n";
    code += v2 + " gsT2 = " + v2 + "(" + f + "(" + rb + ".x), " + f + "(" + rb + ".y));\n";
    code += v2 + " gsC = 3.0 * gsT1 - 2.0 * gsT2;  // the taps were c + o and c + 1.5 o\n";
    code += "float gsR = 0.01 * " + f + "(" + std::string(r19) + ");  // the game's offset radius\n";
    code += std::string("float gsK = ") + (msl ? "gsShadow.x" : "gsShadowK") + ";\n";
    code += "float gsS = 0.0;\n";
    code += std::string("if (gsK <= 0.0) gsS = 0.8 * ") +
            (msl ? "tex1.sample_compare(samplr1, gsT1, uint(rint(as_type<float>(" + ra + ".z))), as_type<float>(" + ra + ".w)) + 0.2 * "
                   "tex1.sample_compare(samplr1, gsT2, uint(rint(as_type<float>(" + rb + ".z))), as_type<float>(" + rb + ".w));\n"
                 : "texture(textureUnitPS1, vec4(gsT1, intBitsToFloat(" + ra + ".z), intBitsToFloat(" + ra + ".w))) + 0.2 * "
                   "texture(textureUnitPS1, vec4(gsT2, intBitsToFloat(" + rb + ".z), intBitsToFloat(" + rb + ".w)));\n");
    code += "else {\n";
    code += shadow_points(msl);
    code += "for (int gsI = 0; gsI < 12; gsI++) gsS += ";
    code += msl ? "tex1.sample_compare(samplr1, gsC + gsP[gsI] * gsR, uint(rint(as_type<float>(" + ra + ".z))), as_type<float>(" + ra + ".w));\n"
                : "texture(textureUnitPS1, vec4(gsC + gsP[gsI] * gsR, intBitsToFloat(" + ra + ".z), intBitsToFloat(" + ra + ".w)));\n";
    code += "gsS = gs_shadow_step(gsS / 12.0, gsK);\n}\n";
    code += a + ".x = " + i + "(gsS);\n" + b + ".x = " + i + "(gsS);  // (0.8 / 0.2 of the same value)\n}\n";
    // replace the second tap first (positions stay valid), then the first with the filter
    src.replace(taps[1].position(0), taps[1].length(0), "");
    src.replace(taps[0].position(0), taps[0].length(0), code);
    return add_shadow_decls(src, msl);
}

// The game's 3-tap Gaussian (one tex0, weights 0.294 / 0.353 / 0.353; horizontal and vertical programs, also
// used by the bloom chain) with its output's G re-stepped (gs_shadow_restep). Used only for the pass that writes
// back into the light buffer the mask wrote (the draw code checks the target). False: not that program.
inline bool add_shadow_restep(std::string& src, bool msl) {
    if (src.find("0x3e969697") == std::string::npos || src.find("0x3eb4b4b5") == std::string::npos) return false;
    if (msl ? src.find("texture2d<float> tex0 [[texture(0)]]") == std::string::npos || src.find("[[texture(1)]]") != std::string::npos
            : src.find("textureUnitPS0;") == std::string::npos || src.find("textureUnitPS1") != std::string::npos)
        return false;
    const std::string write = msl ? "\nout.passPixelColor0 = " : "\npassPixelColor0 = ";
    const size_t w = src.find(write);
    if (w == std::string::npos || src.find(write, w + 1) != std::string::npos) return false;
    const size_t end = src.find('\n', src.find(';', w));
    if (end == std::string::npos) return false;
    src.insert(end + 1, msl ? "out.passPixelColor0.y = gs_shadow_restep(out.passPixelColor0.y, gsShadow.x);\n"
                            : "passPixelColor0.y = gs_shadow_restep(passPixelColor0.y, gsShadowK);\n");
    return add_shadow_decls(src, msl);
}

// the strength's declaration and the filter functions (both rewrites)
inline bool add_shadow_decls(std::string& src, bool msl) {
    if (msl) {
        const std::string entry = "constant SupportBuffer& supportBuffer [[buffer(0)]]";
        const size_t e = src.find(entry);
        if (e == std::string::npos || src.find("fragment FragmentOut main0(") == std::string::npos) return false;
        src.replace(e, entry.size(), entry + ", constant float4& gsShadow [[buffer(30)]]");
        src.insert(src.find("fragment FragmentOut main0("), shadow_pcf_body());
    } else {
        const size_t m = src.find("void main()");
        if (m == std::string::npos) return false;
        src.insert(m, std::string("const float gsShadowK = 1.0;\n") + shadow_pcf_body());
    }
    return true;
}

// Vulkan: the variant's strength in the text add_shadow_filter made (thousandths); false: not such a text
inline bool set_shadow_strength(std::string& src, float k) {
    const std::string decl = "const float gsShadowK = 1.0;";
    const size_t at = src.find(decl);
    if (at == std::string::npos) return false;
    const int t = int(k * 1000.0f + 0.5f) < 0 ? 0 : int(k * 1000.0f + 0.5f) > 4000 ? 4000 : int(k * 1000.0f + 0.5f);
    char v[48];
    std::snprintf(v, sizeof v, "const float gsShadowK = %d.%03d;", t / 1000, t % 1000);
    src.replace(at, decl.size(), v);
    return true;
}

}  // namespace great_sea
