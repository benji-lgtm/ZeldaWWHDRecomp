// Great Sea Renderer shader validation (Vulkan): the fragment shader both backends share
// (gfx/great_sea.h) compiles to SPIR-V with the project's own GLSL compiler, as the renderer builds it.
#include "gfx/great_sea.h"
#include "gfx/great_sea_lighting.h"
#include "gfx/great_sea_soft.h"
#include "gfx/vulkan/great_sea_tags.h"
#include "gfx/vulkan/shader_compiler.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace gfxvk::vk;
int main() {
    const std::string fs = std::string(great_sea::shader_glsl_prefix()) + great_sea::shader_common() + great_sea::contact_shader() + great_sea::shader_glsl_main();
    auto r = compile_shader(fs, ShaderStage::Fragment, 1, 1, {}, false);
    if (!r.error.empty()) std::fprintf(stderr, "%s\n", r.error.c_str());
    assert(r.error.empty() && !r.words.empty());
    std::printf("great_sea GLSL: %zu SPIR-V words\n", r.words.size());

    // the material tag in SPIR-V (vulkan/great_sea_tags.h): a store of output 0 with the tag as alpha before
    // every return of main (here two: an early one and the last)
    const char* game = R"glsl(#version 450
layout(location=0) out vec4 passPixelColor0;
layout(location=0) in vec4 v;
void main() {
    passPixelColor0 = v;
    if (v.x > 0.5) return;
    passPixelColor0 = v * 0.5;
}
)glsl";
    auto g = compile_shader(game, ShaderStage::Fragment, 1, 1, {}, false);
    assert(g.error.empty() && !g.words.empty());
    auto ops = [](const std::vector<uint32_t>& w, uint32_t op) {
        size_t n = 0;
        for (size_t at = 5; at < w.size(); at += w[at] >> 16) n += (w[at] & 0xFFFF) == op;
        return n;
    };
    std::vector<uint32_t> t = g.words;
    assert(great_sea_tags::add_tag_store(t, great_sea::tag_alpha(great_sea::Material::Actor)));
    const size_t returns = ops(t, 253);
    assert(returns == 2 && ops(t, 82) == returns && ops(t, 62) == ops(g.words, 62) + returns && t[3] > g.words[3]);
    // no colour output at location 0: untouched
    auto none = compile_shader("#version 450\nlayout(location=1) out vec4 o;\nvoid main() { o = vec4(1.0); }\n",
                               ShaderStage::Fragment, 1, 1, {}, false);
    std::vector<uint32_t> n = none.words;
    assert(!great_sea_tags::add_tag_store(n, 1.0f) && n == none.words);
    if (const char* dir = std::getenv("GREAT_SEA_TAGS_TEST_OUT"))  // for spirv-val
        if (FILE* f = std::fopen((std::string(dir) + "/tagged.spv").c_str(), "wb")) { std::fwrite(t.data(), 4, t.size(), f); std::fclose(f); }
    std::printf("tag store: %zu returns tagged\n", returns);
    // the character light on GLSL in the decompiler's shape (great_sea_lighting.h): a small program of that
    // shape (interpolants by semantic, the ramp sampled at Sem11's register, the shade colour mixed toward a uniform)
    const std::string shaped = R"(#version 450
layout(set = 1, binding = 5, std140) uniform ufBlock { ivec4 uf_remappedPS[2]; float uf_tex5LodBias; };
layout(set = 1, binding = 4) uniform sampler2D textureUnitPS5;
layout(location = 2) in vec4 passParameterSem3;
layout(location = 3) in vec4 passParameterSem5;
layout(location = 4) in vec4 passParameterSem6;
layout(location = 5) in vec4 passParameterSem7;
layout(location = 8) in vec4 passParameterSem11;
layout(location = 0) out vec4 passPixelColor0;
void main()
{
vec4 R0f = vec4(0.0);
vec4 R3f = vec4(0.0);
vec4 R8f = vec4(0.0);
R3f = passParameterSem5;
R8f = passParameterSem11;
R8f.x = (texture(textureUnitPS5, vec2(R8f.x,R8f.y),uf_tex5LodBias).x);
R0f.x = R8f.x * (-(R3f.x) + intBitsToFloat(uf_remappedPS[0].x)) + R3f.x;
R0f = mix(R0f, passParameterSem3, passParameterSem3.w);
passPixelColor0 = vec4(R0f.x, R0f.y, R0f.z, 1.0);
}
)";
    std::string lit = shaped;
    assert(great_sea::add_character_lighting_glsl(lit) && lit != shaped);
    assert(lit.find("gs_ramp(textureUnitPS5, vec2(R8f.x,R8f.y), uf_tex5LodBias, gsK)") != std::string::npos);
    assert(lit.find("intBitsToFloat(uf_remappedPS[0].xyz), gsK)") != std::string::npos);  // the sun's colour found
    assert(great_sea::set_character_strength(lit, 1.3f) && lit.find("const float gsK = 1.300;") != std::string::npos);
    auto lc = compile_shader(lit, ShaderStage::Fragment, 1, 1, {}, false);
    if (lc.words.empty()) std::fprintf(stderr, "%s\n", lc.error.c_str());
    assert(!lc.words.empty());
    std::vector<uint32_t> lt = lc.words;
    assert(great_sea_tags::add_tag_store(lt, great_sea::tag_alpha(great_sea::Material::Actor)));
    // the decompiler's CRLF line ends
    std::string crlf;
    for (char c : shaped) crlf += c == '\n' ? std::string("\r\n") : std::string(1, c);
    assert(great_sea::add_character_lighting_glsl(crlf));
    assert(!compile_shader(crlf, ShaderStage::Fragment, 1, 1, {}, false).words.empty());
    // another shape (no ramp sample at Sem11's register): untouched
    std::string other = shaped;
    other.replace(other.find("vec2(R8f.x,R8f.y)"), 17, "vec2(R8f.y,R8f.x)");
    const std::string before = other;
    assert(!great_sea::add_character_lighting_glsl(other) && other == before);
    std::printf("character light: GLSL rewrite compiles\n");
    // soft particles (great_sea_soft.h): the GLSL fade compiles for both blend modes, with an early return and a
    // discard in the game's main; other shapes stay untouched
    const std::string effect = R"(#version 450
layout(set = 1, binding = 1) uniform sampler2D textureUnitPS0;
layout(location = 0) in vec4 passParameterSem0;
layout(location = 0) out vec4 passPixelColor0;
void main()
{
vec4 R0f = texture(textureUnitPS0, passParameterSem0.xy) * passParameterSem0;
if (R0f.w < 0.01) discard;
passPixelColor0 = R0f;
if (R0f.x > 0.5) return;
passPixelColor0.xyz *= 0.5;
}
)";
    for (int mode : {1, 2}) {
        std::string soft = effect;
        assert(great_sea::add_soft_fade_glsl(soft, mode) && soft.find("void gs_game_main()") != std::string::npos);
        auto sc = compile_shader(soft, ShaderStage::Fragment, 1, 1, {}, false);
        if (sc.words.empty()) std::fprintf(stderr, "%s\n", sc.error.c_str());
        assert(!sc.words.empty());
    }
    std::string twice = effect;
    assert(great_sea::add_soft_fade_glsl(twice, 1) && !great_sea::add_soft_fade_glsl(twice, 1));
    std::string badMode = effect;
    assert(!great_sea::add_soft_fade_glsl(badMode, 0) && badMode == effect);
    std::printf("soft particles: GLSL fade compiles\n");
    return 0;
}
