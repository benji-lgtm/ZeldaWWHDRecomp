// Great Sea Renderer shader validation (Vulkan): the fragment shader both backends share
// (gfx/great_sea.h) compiles to SPIR-V with the project's own GLSL compiler, as the renderer builds it.
#include "gfx/great_sea.h"
#include "gfx/vulkan/shader_compiler.h"

#include <cassert>
#include <cstdio>
#include <string>

using namespace gfxvk::vk;
int main() {
    const std::string fs = std::string(great_sea::shader_glsl_prefix()) + great_sea::shader_common() + great_sea::contact_shader() + great_sea::shader_glsl_main();
    auto r = compile_shader(fs, ShaderStage::Fragment, 1, 1, {}, false);
    if (!r.error.empty()) std::fprintf(stderr, "%s\n", r.error.c_str());
    assert(r.error.empty() && !r.words.empty());
    std::printf("great_sea GLSL: %zu SPIR-V words\n", r.words.size());
    return 0;
}
