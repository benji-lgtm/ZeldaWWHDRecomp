// Great Sea Renderer shader validation (Vulkan): the fragment shader both backends share
// (gfx/great_sea.h) compiles to SPIR-V with the project's own GLSL compiler, as the renderer builds it.
#include "gfx/great_sea.h"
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
    return 0;
}
