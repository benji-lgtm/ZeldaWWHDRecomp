// Great Sea Renderer: soft particles. The game's effect billboards (spray, splashes, smoke, dust) are blended
// quads drawn with the depth test on and depth writes off; where one passes through the water, the ground or a
// wall its depth test cuts it along a hard line. In Great Sea mode such a draw uses a variant of its pixel shader
// that fades its contribution out as the fragment comes within kSoftFadeDistance (view depth, game units) of the
// scene depth behind it. The scene depth is a copy of the 3D depth buffer taken in the frame before the first
// such draw (and again after more depth was drawn, a few times at most), since a pass cannot read its own depth
// attachment.
//
// Which draws (the backends decide per draw, nothing from the game's data): a blended draw into the scene target
// (great_sea::scene_target) with the scene's depth bound, depth test on, depth writes off, whose pixel shader is
// none of the 3D materials (great_sea::classify Other: the sea, ground and characters are never softened) and
// whose colour blend is one this can fade (soft_mode). The variant is built in the background like the tagged
// variants; until it (and its pipeline) is ready the draw is drawn as before.
//
// WWHD_GREAT_SEA_SOFT_PARTICLES=0 turns it off (comparisons); WWHD_GREAT_SEA_SOFT_LOG=1 logs each new candidate
// pixel shader once (what it reads, its blend), for recognising effect programs; WWHD_GREAT_SEA_SOFT_DEBUG=1 shows
// the fade (soft_debug).
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace great_sea {

constexpr float kSoftFadeDistance = 24.0f;  // view-depth distance (game units; Link is ~100 tall) of the fade
constexpr int kSoftTexture = 30;            // Metal: fragment texture index of the depth copy
constexpr int kSoftBuffer = 29;             // Metal: fragment buffer index of the parameters (float4 below)
constexpr int kSoftCopiesPerFrame = 4;      // depth copies per frame at most (a copy ends the render pass)
// Decals lying on the surface behind them (the swimming wake, ripples, ground marks) must not fade: there the
// effect's depth slope matches the scene's. The mismatch of the two slopes (view depth change per pixel, relative
// to the view depth, at 720 lines) below kSoftFlatBelow keeps the effect as drawn; above kSoftFlatAbove it fades
// fully. A camera-facing billboard (slope 0) through the sea differs by ~0.0017 at 30 degrees, ~0.005 at 10.
constexpr float kSoftFlatBelow = 0.0004f, kSoftFlatAbove = 0.0016f;

// on unless WWHD_GREAT_SEA_SOFT_PARTICLES=0 (read once)
inline bool soft_allowed() {
    static const bool on = [] { const char* e = std::getenv("WWHD_GREAT_SEA_SOFT_PARTICLES"); return !e || std::strcmp(e, "0"); }();
    return on;
}
inline bool soft_log() {
    static const bool on = [] { const char* e = std::getenv("WWHD_GREAT_SEA_SOFT_LOG"); return e && std::strcmp(e, "0"); }();
    return on;
}

// A pixel shader that may be an effect's (besides being none of the 3D materials): it samples a texture and
// reads its per-draw values from uniform blocks, as the game's 3D programs do. Uniform registers are the HUD's
// and the full-screen post effects' way (some of those draw with the depth test on: they must not fade).
inline bool soft_program(int textures, int registers) { return textures > 0 && registers == 0; }

// How a blended draw's contribution is faded, from colour target 0's CB_BLENDn_CONTROL (GX2 factors):
// 1: scale the output's alpha (src factor SRC_ALPHA: "over" and alpha-weighted additive),
// 2: scale colour and alpha (src factor ONE: premultiplied "over" and plain additive),
// 0: neither (multiplicative and other blends: fading them would need a different neutral value).
// Only dst + src and dst - src (the source added or taken away) are faded.
inline int soft_mode(uint32_t blendControl) {
    const uint32_t src = blendControl & 31, fcn = (blendControl >> 5) & 7, dst = (blendControl >> 8) & 31;
    if (fcn != 0 && fcn != 4) return 0;
    const bool dstOk = dst == 1 || dst == 5 || dst == 0x0C;  // ONE, ONE_MINUS_SRC_ALPHA, BOTH_INV_SRC_ALPHA
    if (!dstOk) return 0;
    if (src == 4 || src == 0x0B) return 1;  // SRC_ALPHA, BOTH_SRC_ALPHA
    if (src == 1) return 2;                 // ONE
    return 0;
}

// WWHD_GREAT_SEA_SOFT_DEBUG=1: every faded draw is drawn opaque, red where it fades out, green where it stays
inline bool soft_debug() {
    static const bool on = [] { const char* e = std::getenv("WWHD_GREAT_SEA_SOFT_DEBUG"); return e && std::strcmp(e, "0"); }();
    return on;
}
// the parameters the variant reads (Metal buffer kSoftBuffer): near, far, 1 / fade distance, mode (3: debug view)
inline void soft_params(float znear, float zfar, int mode, float out[4]) {
    out[0] = znear;
    out[1] = zfar;
    out[2] = 1.0f / kSoftFadeDistance;
    out[3] = soft_debug() ? 3.0f : float(mode);
}

// view depth of a depth-buffer value (as great_sea.h gs_viewz) and the fade the variant applies (host reference)
inline float soft_viewz(float d, float n, float f) { return n * f / (f - std::min(d, 0.99999f) * (f - n)); }
inline float soft_fade(float sceneDepth, float fragDepth, float n, float f) {
    return std::clamp((soft_viewz(sceneDepth, n, f) - soft_viewz(fragDepth, n, f)) / kSoftFadeDistance, 0.0f, 1.0f);
}
// the fade kept from an effect lying on the surface: `mismatch` = |scene slope - effect slope| / view depth at 720
// lines (as the shaders compute it); 1 = no fade at all
inline float soft_flat_keep(float fade, float mismatch) {
    const float t = std::clamp((mismatch - kSoftFlatBelow) / (kSoftFlatAbove - kSoftFlatBelow), 0.0f, 1.0f);
    return 1.0f + (fade - 1.0f) * t * t * (3.0f - 2.0f * t);
}

// render thread or draw threads: the near and far of the frame's 3D camera (great_sea.cpp, from on_camera);
// false while there is none
bool camera_depth_range(float& znear, float& zfar);

// The translated pixel shader (MSL) with the fade: the depth copy and the parameters added to the entry point,
// the output scaled before every `return out;`. False (source unchanged) when the shape is unexpected or the
// indices are taken.
inline bool add_soft_fade(std::string& src) {
    const std::string entry = "FragmentIn in [[stage_in]]";
    const std::string ret = "return out;";
    const std::string out0 = "out.passPixelColor0";
    const std::string tex = "[[texture(" + std::to_string(kSoftTexture) + ")]]";
    const std::string buf = "[[buffer(" + std::to_string(kSoftBuffer) + ")]]";
    const size_t at = src.find(entry);
    if (at == std::string::npos || src.find(entry, at + 1) != std::string::npos || src.find(ret) == std::string::npos ||
        src.find(out0) == std::string::npos || src.find(tex) != std::string::npos || src.find(buf) != std::string::npos)
        return false;
    // the fragment's view depth and its slope across the pixel quad, at the entry (derivatives in uniform flow)
    const std::string prologue =
        "\nfloat gsZp = gsSoft.x * gsSoft.y / (gsSoft.y - min(in.position.z, 0.99999) * (gsSoft.y - gsSoft.x));\n"
        "float2 gsGp = float2(dfdx(gsZp), dfdy(gsZp));\n";
    char flat[96];
    std::snprintf(flat, sizeof flat, "smoothstep(%.6f, %.6f, ", kSoftFlatBelow, kSoftFlatAbove);
    const std::string fade =
        "{ uint2 gsM = uint2(gsSoftDepth.get_width() - 1, gsSoftDepth.get_height() - 1);\n"
        "  uint2 gsP = min(uint2(in.position.xy), gsM);\n"
        "  float gsN = gsSoft.x, gsF = gsSoft.y;\n"
        "  float3 gsD = float3(gsSoftDepth.read(gsP), gsSoftDepth.read(min(gsP + uint2(1, 0), gsM)), gsSoftDepth.read(min(gsP + uint2(0, 1), gsM)));\n"
        "  float3 gsZs = gsN * gsF / (gsF - min(gsD, float3(0.99999)) * (gsF - gsN));\n"
        "  float gsK = clamp((gsZs.x - gsZp) * gsSoft.z, 0.0, 1.0);\n"
        "  float gsR = length(float2(gsZs.y - gsZs.x, gsZs.z - gsZs.x) - gsGp) / max(gsZp, 1e-3) * float(gsM.y + 1) / 720.0;\n"
        "  gsK = mix(1.0, gsK, " + std::string(flat) + "gsR));  // lying on the surface (a wake, a ripple): kept\n"
        "  if (gsSoft.w > 2.5) out.passPixelColor0 = float4(1.0 - gsK, gsK, 0.0, 1.0);\n"
        "  else out.passPixelColor0 *= float4(float3(gsSoft.w > 1.5 ? gsK : 1.0), gsK); }\n";
    std::string s = src;
    s.insert(at + entry.size(), ", depth2d<float> gsSoftDepth " + tex + ", constant float4& gsSoft " + buf);
    const size_t body = s.find('{', at);
    if (body == std::string::npos) return false;
    s.insert(body + 1, prologue);
    std::string out;
    size_t from = 0;
    for (size_t r = s.find(ret, body); r != std::string::npos; r = s.find(ret, r + ret.size())) {
        out.append(s, from, r - from);
        out += fade;
        from = r;
    }
    out.append(s, from, std::string::npos);
    src.swap(out);
    return true;
}

// Vulkan (vulkan/draw.cpp, the copy in vulkan/great_sea.cpp): the same fade on the GLSL the
// backend compiles. Game draws have no push constants, so this variant needs no near/far: it reads a copy of
// the scene depth already turned into view depth (R32F, set 1 binding kSoftBindingGlsl) and takes its own view
// depth from gl_FragCoord.w (1 / clip w). The blend mode is a constant of the variant. The game's main is
// renamed and called from a new main that fades the output after it. False (unchanged) when the shape differs.
constexpr int kSoftBindingGlsl = 30;
inline bool add_soft_fade_glsl(std::string& src, int mode) {
    const std::string fn = "void main()";
    const std::string out0 = "out vec4 passPixelColor0;";
    const std::string binding = "binding = " + std::to_string(kSoftBindingGlsl) + ")";
    const size_t at = src.find(fn);
    if ((mode != 1 && mode != 2) || at == std::string::npos || src.find(fn, at + 1) != std::string::npos ||
        src.find(out0) == std::string::npos || src.find(binding) != std::string::npos || src.find("gs_game_main") != std::string::npos)
        return false;
    char tail[1200];
    std::snprintf(tail, sizeof tail,
                  "\nvoid main() {\n"
                  "  gs_game_main();\n"
                  "  ivec2 gsP = clamp(ivec2(gl_FragCoord.xy), ivec2(0), textureSize(gsSoftDepth, 0) - 1);\n"
                  "  ivec2 gsM = textureSize(gsSoftDepth, 0) - 1;\n"
                  "  float gsZp = 1.0 / gl_FragCoord.w;\n"
                  "  vec3 gsZs = vec3(texelFetch(gsSoftDepth, gsP, 0).x, texelFetch(gsSoftDepth, min(gsP + ivec2(1, 0), gsM), 0).x,\n"
                  "                   texelFetch(gsSoftDepth, min(gsP + ivec2(0, 1), gsM), 0).x);\n"
                  "  float gsK = clamp((gsZs.x - gsZp) * %.6f, 0.0, 1.0);\n"
                  "  float gsR = length(vec2(gsZs.y - gsZs.x, gsZs.z - gsZs.x) - vec2(dFdx(gsZp), dFdy(gsZp))) / max(gsZp, 1e-3) * float(gsM.y + 1) / 720.0;\n"
                  "  gsK = mix(1.0, gsK, smoothstep(%.6f, %.6f, gsR));\n"
                  "  passPixelColor0 *= vec4(vec3(%s), gsK);\n"
                  "}\n",
                  1.0f / kSoftFadeDistance, kSoftFlatBelow, kSoftFlatAbove, mode == 2 ? "gsK" : "1.0");
    src.replace(at, fn.size(), "layout(set = 1, " + binding + " uniform sampler2D gsSoftDepth;\nvoid gs_game_main()");
    src += tail;
    return true;
}
// the variant's blend mode in a text made with mode 1 (Vulkan builds one text per program and compiles the mode a
// draw needs: great_sea_text_tag's strength is mode / 10); false for another mode or another text
inline bool set_soft_mode(std::string& src, float k) {
    const int mode = int(k * 10.0f + 0.5f);
    const std::string one = "passPixelColor0 *= vec4(vec3(1.0), gsK);";
    const size_t at = src.rfind(one);
    if ((mode != 1 && mode != 2) || at == std::string::npos) return false;
    if (soft_debug()) src.replace(at, one.size(), "passPixelColor0 = vec4(1.0 - gsK, gsK, 0.0, 1.0);");
    else if (mode == 2) src.replace(at, one.size(), "passPixelColor0 *= vec4(vec3(gsK), gsK);");
    return true;
}

}  // namespace great_sea
