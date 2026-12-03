// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, Vulkan: the scene pass at the first TV layout (gfx/great_sea.h). The finished scene
// is copied aside (vkCmdCopyImage), then one full-screen triangle reads the copy and the scene's depth and
// writes the treated picture back into the scene target, before the HUD is drawn into it. Built like the
// passes of "60 fps (generated)" (reproj.cpp): tracked layouts, dynamic rendering or its render-pass
// fallback, the shared descriptor pool and pipeline cache.
#include "Cafe/HW/Latte/ISA/LatteReg.h"
#include "Cafe/HW/Latte/ISA/RegDefines.h"
#include "../great_sea.h"
#include "../great_sea_soft.h"
#include "backend.h"
#include "deferred_dispatch.h"
#include "pass.h"
#include "shaders.h"
#include "stereo.h"
#include "runtime.h"

#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>

namespace gfxvk {
namespace {

constexpr VkShaderStageFlags kStages = VK_SHADER_STAGE_FRAGMENT_BIT;

// binding 2 (GLSL "GX"): what does not fit the 128-byte push constant
struct Extras {
    great_sea::SkyUniforms sky;
    great_sea::SeaUniforms sea;
};
static_assert(sizeof(Extras) == 224, "std140: fourteen vec4");

const char* kVertex = R"glsl(#version 450
void main() {
 vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
 gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)glsl";

struct State {
    VkDevice device = VK_NULL_HANDLE;
    VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkSampler nearest = VK_NULL_HANDLE;
    std::unordered_map<uint32_t, VkPipeline> pipelines;  // by target VkFormat
    std::unique_ptr<Surface> copy;  // the scene as the game drew it (one, remade on a size or format change)
    bool failed = false;
} S;

// an existing game surface (no lookup side effects): 2D, one level and layer, of guest size w x h (0: any)
Surface* find_surface(uint32_t addr, uint32_t w, uint32_t h, bool depth) {
    if (!addr) return nullptr;
    Surface* best = nullptr;
    auto range = R.surfaces.equal_range(addr);
    for (auto it = range.first; it != range.second; ++it) {
        Surface* s = it->second.get();
        if (s->isDepth != depth || !s->image || !s->view || s->evicted || s->imageType != VK_IMAGE_TYPE_2D || s->mips != 1 ||
            s->arrayLayers != 1)
            continue;
        if (w && (s->width != w || s->height != h)) continue;
        if (!best || s->writeSeq > best->writeSeq) best = s;
    }
    return best;
}

VkShaderModule shader_module(const std::string& source, bool vertex) {
    std::string error;
    auto words = vk::compile_glsl(source, vertex, &error);
    if (words.empty() || !error.empty()) {
        LOG("[greatsea] Vulkan shader failed: %s", error.c_str());
        return VK_NULL_HANDLE;
    }
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    ci.codeSize = words.size() * 4;
    ci.pCode = words.data();
    VkShaderModule m = VK_NULL_HANDLE;
    if (vkCreateShaderModule(R.device, &ci, nullptr, &m) != VK_SUCCESS) return VK_NULL_HANDLE;
    return m;
}

bool make_layout() {
    if (S.device && S.device != R.device) S = State{};  // a new device: the old objects went with it
    S.device = R.device;
    if (S.layout) return true;
    VkDescriptorSetLayoutBinding b[3];
    for (uint32_t i = 0; i < 2; i++) b[i] = {i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, kStages, nullptr};
    b[2] = {2, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, kStages, nullptr};  // the sky and sea blocks (Extras)
    VkDescriptorSetLayoutCreateInfo dci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dci.bindingCount = 3;
    dci.pBindings = b;
    if (vkCreateDescriptorSetLayout(R.device, &dci, nullptr, &S.dsl) != VK_SUCCESS) return false;
    VkPushConstantRange push{kStages, 0, sizeof(great_sea::Uniforms)};
    VkPipelineLayoutCreateInfo lci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    lci.setLayoutCount = 1;
    lci.pSetLayouts = &S.dsl;
    lci.pushConstantRangeCount = 1;
    lci.pPushConstantRanges = &push;
    if (vkCreatePipelineLayout(R.device, &lci, nullptr, &S.layout) != VK_SUCCESS) return false;
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    si.magFilter = si.minFilter = VK_FILTER_NEAREST;
    si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.maxLod = 0;
    return vkCreateSampler(R.device, &si, nullptr, &S.nearest) == VK_SUCCESS;
}

VkPipeline pipeline_for(VkFormat format) {
    if (auto it = S.pipelines.find(uint32_t(format)); it != S.pipelines.end()) return it->second;
    const std::string fsSrc = std::string(great_sea::shader_glsl_prefix()) + great_sea::shader_common() + great_sea::contact_shader() + great_sea::shader_glsl_main();
    VkShaderModule vs = shader_module(kVertex, true), fs = shader_module(fsSrc, false);
    VkPipeline pipe = VK_NULL_HANDLE;
    if (vs && fs) {
        VkPipelineShaderStageCreateInfo stages[2]{};
        for (int i = 0; i < 2; i++) {
            stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
            stages[i].module = i ? fs : vs;
            stages[i].pName = "main";
        }
        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        vp.viewportCount = vp.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        rs.polygonMode = VK_POLYGON_MODE_FILL;
        rs.cullMode = VK_CULL_MODE_NONE;
        rs.lineWidth = 1;
        VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo dss{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        VkPipelineColorBlendAttachmentState blend{};
        blend.colorWriteMask = 15;
        VkPipelineColorBlendStateCreateInfo bs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        bs.attachmentCount = 1;
        bs.pAttachments = &blend;
        VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        ds.dynamicStateCount = 2;
        ds.pDynamicStates = dyn;
        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachmentFormats = &format;
        VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        pipeline_targets(ci, rendering);  // (a render pass on devices without dynamic rendering)
        ci.stageCount = 2;
        ci.pStages = stages;
        ci.pVertexInputState = &vi;
        ci.pInputAssemblyState = &ia;
        ci.pViewportState = &vp;
        ci.pRasterizationState = &rs;
        ci.pMultisampleState = &ms;
        ci.pDepthStencilState = &dss;
        ci.pColorBlendState = &bs;
        ci.pDynamicState = &ds;
        ci.layout = S.layout;
        if (vkCreateGraphicsPipelines(R.device, R.pipelineCache, 1, &ci, nullptr, &pipe) != VK_SUCCESS) pipe = VK_NULL_HANDLE;
    }
    if (vs) vkDestroyShaderModule(R.device, vs, nullptr);
    if (fs) vkDestroyShaderModule(R.device, fs, nullptr);
    if (!fs) S.failed = true;  // the shader itself: no format will work
    LOG("[greatsea] Vulkan pipeline for format %d %s", int(format), pipe ? "made" : "failed");
    S.pipelines.emplace(uint32_t(format), pipe);
    return pipe;
}

bool ensure_copy(const Surface* like) {
    if (S.copy && S.copy->image && S.copy->fmt.pixel == like->fmt.pixel && S.copy->extent.width == like->extent.width &&
        S.copy->extent.height == like->extent.height)
        return true;
    if (S.copy) destroy_surface_image(S.copy.get());
    S.copy = std::make_unique<Surface>();
    Surface* s = S.copy.get();
    s->width = like->extent.width;
    s->height = like->extent.height;
    s->format = like->format;
    s->fmt = like->fmt;
    s->scale = 1;
    s->gpuWritten = true;  // (never uploaded from guest memory)
    s->dirty = false;
    try {
        create_surface_image(s, false, {like->extent.width, like->extent.height, 1});
    } catch (const std::exception& e) {
        LOG("[greatsea] scene copy %ux%u failed: %s", like->extent.width, like->extent.height, e.what());
        S.copy.reset();
        return false;
    }
    if ((s->usage & (VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT)) !=
        (VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT)) {
        LOG("[greatsea] scene copy: format %d cannot be sampled and copied into", int(s->fmt.pixel));
        S.failed = true;
        return false;
    }
    return true;
}

void sampled(Surface* s) {
    transition_image(s, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
}

}  // namespace

// ---- soft particles (great_sea_soft.h): the scene depth, as view depth (R32F), for the fading effect variants
namespace {
const char* kSoftCopyFragment = R"glsl(#version 450
layout(push_constant) uniform P { vec4 nf; } p;
layout(set=0, binding=0) uniform sampler2D depthTex;
layout(location=0) out vec4 color;
void main() {
 float d = min(texelFetch(depthTex, ivec2(gl_FragCoord.xy), 0).r, 0.99999);
 color = vec4(p.nf.x * p.nf.y / (p.nf.y - d * (p.nf.y - p.nf.x)), 0.0, 0.0, 1.0);
}
)glsl";
struct SoftState {
    VkDevice device = VK_NULL_HANDLE;
    VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkSampler sampler = VK_NULL_HANDLE;
    VkPipeline pipe = VK_NULL_HANDLE;
    std::unique_ptr<Surface> copy;
    uint64_t frame = ~0ull;
    int copies = 0;
    bool dirty = true, failed = false;
} SS;

bool soft_setup() {
    if (SS.device && SS.device != R.device) SS = {};  // (a new device: the old objects went with it)
    if (SS.failed) return false;
    if (SS.pipe) return true;
    SS.device = R.device;
    SS.failed = true;  // until made
    VkDescriptorSetLayoutBinding b{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo ci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    ci.bindingCount = 1;
    ci.pBindings = &b;
    if (vkCreateDescriptorSetLayout(R.device, &ci, nullptr, &SS.dsl) != VK_SUCCESS) return false;
    VkPushConstantRange push{VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16};
    VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    li.setLayoutCount = 1;
    li.pSetLayouts = &SS.dsl;
    li.pushConstantRangeCount = 1;
    li.pPushConstantRanges = &push;
    if (vkCreatePipelineLayout(R.device, &li, nullptr, &SS.layout) != VK_SUCCESS) return false;
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    si.magFilter = si.minFilter = VK_FILTER_NEAREST;
    si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    if (vkCreateSampler(R.device, &si, nullptr, &SS.sampler) != VK_SUCCESS) return false;
    VkShaderModule vs = shader_module(kVertex, true), fs = shader_module(kSoftCopyFragment, false);
    if (vs && fs) {
        VkPipelineShaderStageCreateInfo stages[2]{};
        for (int i = 0; i < 2; i++) {
            stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
            stages[i].module = i ? fs : vs;
            stages[i].pName = "main";
        }
        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        vp.viewportCount = vp.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        rs.polygonMode = VK_POLYGON_MODE_FILL;
        rs.cullMode = VK_CULL_MODE_NONE;
        rs.lineWidth = 1;
        VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo dss{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        VkPipelineColorBlendAttachmentState blend{};
        blend.colorWriteMask = 15;
        VkPipelineColorBlendStateCreateInfo bs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        bs.attachmentCount = 1;
        bs.pAttachments = &blend;
        VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        ds.dynamicStateCount = 2;
        ds.pDynamicStates = dyn;
        const VkFormat format = VK_FORMAT_R32_SFLOAT;
        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachmentFormats = &format;
        VkGraphicsPipelineCreateInfo gi{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        pipeline_targets(gi, rendering);
        gi.stageCount = 2;
        gi.pStages = stages;
        gi.pVertexInputState = &vi;
        gi.pInputAssemblyState = &ia;
        gi.pViewportState = &vp;
        gi.pRasterizationState = &rs;
        gi.pMultisampleState = &ms;
        gi.pDepthStencilState = &dss;
        gi.pColorBlendState = &bs;
        gi.pDynamicState = &ds;
        gi.layout = SS.layout;
        if (vkCreateGraphicsPipelines(R.device, R.pipelineCache, 1, &gi, nullptr, &SS.pipe) != VK_SUCCESS) SS.pipe = VK_NULL_HANDLE;
    }
    if (vs) vkDestroyShaderModule(R.device, vs, nullptr);
    if (fs) vkDestroyShaderModule(R.device, fs, nullptr);
    LOG("[gs soft] Vulkan depth copy pipeline %s", SS.pipe ? "made" : "failed: soft particles stay off");
    SS.failed = !SS.pipe;
    return SS.pipe;
}

bool soft_copy_fits(const Surface* depth) {
    if (SS.copy && SS.copy->image && SS.copy->extent.width == depth->extent.width && SS.copy->extent.height == depth->extent.height)
        return true;
    if (SS.copy) destroy_surface_image(SS.copy.get());
    SS.copy = std::make_unique<Surface>();
    Surface* s = SS.copy.get();
    s->width = depth->extent.width;
    s->height = depth->extent.height;
    s->format = 0x80E;  // GX2 R32_FLOAT
    s->fmt = format_info(s->format, false);
    s->scale = 1;
    s->gpuWritten = true;  // (never uploaded from guest memory)
    s->dirty = false;
    try {
        create_surface_image(s, true, {s->width, s->height, 1});
    } catch (const std::exception& e) {
        LOG("[gs soft] depth copy %ux%u failed: %s", s->width, s->height, e.what());
        SS.copy.reset();
        SS.failed = true;
        return false;
    }
    if (s->fmt.pixel != VK_FORMAT_R32_SFLOAT ||
        (s->usage & (VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)) !=
            (VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)) {
        LOG("[gs soft] depth copy: R32F cannot be drawn into and sampled");
        SS.failed = true;
        return false;
    }
    return true;
}

VkImageView soft_depth_view(Surface* s, uint32_t layer) {
    const uint32_t key = 0x9F000000u | layer;  // freed with the surface's other sampled views
    if (auto it = s->sampledViews.find(key); it != s->sampledViews.end()) return it->second;
    VkImageViewCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    info.image = s->image;
    info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    info.format = s->fmt.pixel;
    info.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, layer, 1};
    VkImageView view = VK_NULL_HANDLE;
    if (vkCreateImageView(R.device, &info, nullptr, &view) != VK_SUCCESS) return VK_NULL_HANDLE;
    s->sampledViews.emplace(key, view);
    return view;
}
}  // namespace

// draw.cpp: a draw wrote the 3D depth buffer (the copy is behind it)
void great_sea_soft_depth_written() { SS.dirty = true; }

// draw.cpp, before a faded effect draw's pass begins: the copy of `depth` (remade when behind, ending the open pass;
// kSoftCopiesPerFrame at most per frame, then the last one stays) and its sampler; false: none (draw it as before)
bool great_sea_soft_depth(Surface* depth, uint32_t slice, VkImageView& view, VkSampler& sampler) {
    float zn = 0, zf = 0;
    if (!depth || !(depth->usage & VK_IMAGE_USAGE_SAMPLED_BIT) || !great_sea::camera_depth_range(zn, zf) || !soft_setup())
        return false;
    if (SS.frame != R.frame) SS.frame = R.frame, SS.copies = 0, SS.dirty = true;
    const bool fits = SS.copy && SS.copy->image && SS.copy->extent.width == depth->extent.width &&
                      SS.copy->extent.height == depth->extent.height;
    if (SS.dirty || !fits) {
        if (SS.copies >= great_sea::kSoftCopiesPerFrame) {
            if (!SS.copies || !fits) return false;
        } else {
            VkImageView src = soft_depth_view(depth, slice);
            if (!src || !soft_copy_fits(depth)) return false;
            Surface* c = SS.copy.get();
            end_encoder();
            transition_image(depth, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
            transition_image(c, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                             VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
            VkDescriptorSet set = VK_NULL_HANDLE;
            VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
            alloc.descriptorPool = R.descriptorPool;
            alloc.descriptorSetCount = 1;
            alloc.pSetLayouts = &SS.dsl;
            vk_check(vkAllocateDescriptorSets(R.device, &alloc, &set), "soft particle descriptor set");
            VkDescriptorImageInfo ii{SS.sampler, src, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            w.dstSet = set, w.dstBinding = 0, w.descriptorCount = 1;
            w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, w.pImageInfo = &ii;
            vkUpdateDescriptorSets(R.device, 1, &w, 0, nullptr);
            VkCommandBuffer cmd = command_buffer();
            VkRenderingAttachmentInfo att{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            att.imageView = c->view;
            att.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            att.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;  // every pixel is written
            att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            const VkExtent2D extent{c->extent.width, c->extent.height};
            VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
            ri.renderArea.extent = extent;
            ri.layerCount = 1;
            ri.colorAttachmentCount = 1;
            ri.pColorAttachments = &att;
            begin_pass(cmd, ri, [&] { return color_pass(c->fmt.pixel, c->layout); });
            ++R.renderPassCount;
            VkViewport viewport{0, 0, float(extent.width), float(extent.height), 0, 1};
            VkRect2D area{{0, 0}, extent};
            const float nf[4] = {zn, zf, 0, 0};
            record::vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, SS.pipe);
            record::vkCmdSetViewport(cmd, 0, 1, &viewport);
            record::vkCmdSetScissor(cmd, 0, 1, &area);
            record::vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, SS.layout, 0, 1, &set, 0, nullptr);
            record::vkCmdPushConstants(cmd, SS.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof nf, nf);
            record::vkCmdDraw(cmd, 3, 1, 0, 0);
            end_pass(cmd);
            mark_gpu_written(c);
            sampled(c);
            SS.copies++;
            SS.dirty = false;
            static bool logged = false;
            if (!logged) LOG("[gs soft] Vulkan: first scene depth copy (%ux%u, near %.1f far %.1f)", extent.width, extent.height, zn, zf);
            logged = true;
        }
    }
    view = SS.copy->view;
    sampler = SS.sampler;
    return true;
}

// render thread (OP_FRAMEGEN_LAYOUT): a layout root is about to be drawn into the bound colour target
void great_sea_scene(const uint32_t* regs) {
    if (!great_sea::scene_pass_active() || S.failed || stereo::frame.mode != stereo::Off) return;
    const uint32_t guestW = regs[mmCB_COLOR0_TILE] & 0xFFFF, guestH = regs[mmCB_COLOR0_FRAG];
    if (!great_sea::is_tv_scene(guestW, guestH)) return;
    Surface* color = find_surface(regs[mmCB_COLOR0_BASE], guestW, guestH, false);
    if (!color || color->fmt.depth || color->fmt.kind != FormatInfo::FLOAT || !(color->usage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT))
        return;
    // the scene's depth: the TV-sized depth buffer bound for the HUD, else the main 3D pass's
    Surface* depth = find_surface(regs[mmDB_DEPTH_BASE], 0, 0, true);
    auto fits = [&](Surface* d) {
        return d && d->extent.width == color->extent.width && d->extent.height == color->extent.height &&
               (d->usage & VK_IMAGE_USAGE_SAMPLED_BIT);
    };
    if (!fits(depth)) depth = find_surface(R.mainDepthAddr, 0, 0, true);
    if (!fits(depth)) depth = nullptr;
    great_sea::set_scene_target(color->addr);  // the target whose unblended draws write material tags (draw.cpp)
    great_sea::Uniforms u;
    if (!great_sea::frame_uniforms(R.frame, guestW, guestH, color->extent.width, color->extent.height, depth != nullptr, bool(R.tv.srgb),
                                     true /* material tags in the scene's alpha (great_sea_tags.h) */, u))
        return;
    if (!make_layout()) {
        S.failed = true;
        LOG("[greatsea] Vulkan layout failed: the pass stays off");
        return;
    }
    const VkPipeline pipe = pipeline_for(color->fmt.pixel);
    if (!pipe || !ensure_copy(color)) return;
    UploadSlice extras = allocate_upload(sizeof(Extras), 256);
    {
        Extras x;
        x.sky = great_sea::sky_uniforms();
        great_sea::frame_sea(x.sea);
        std::memcpy(extras.mapped, &x, sizeof x);
    }
    VkCommandBuffer cmd = command_buffer();
    // copy the scene aside
    transition_image(color, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);
    transition_image(S.copy.get(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
    VkImageCopy r{};
    r.srcSubresource = r.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    r.extent = {color->extent.width, color->extent.height, 1};
    record::vkCmdCopyImage(cmd, color->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, S.copy->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                           1, &r);
    mark_gpu_written(S.copy.get());
    sampled(S.copy.get());
    if (depth) sampled(depth);
    // the pass, into the scene target
    VkDescriptorSet set = VK_NULL_HANDLE;
    VkDescriptorSetAllocateInfo allocation{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    allocation.descriptorPool = R.descriptorPool;
    allocation.descriptorSetCount = 1;
    allocation.pSetLayouts = &S.dsl;
    vk_check(vkAllocateDescriptorSets(R.device, &allocation, &set), "great sea descriptor set");
    VkDescriptorImageInfo ii[2] = {{S.nearest, S.copy->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                   {S.nearest, (depth ? depth : S.copy.get())->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
    VkDescriptorBufferInfo bi{extras.buffer, extras.offset, sizeof(Extras)};
    VkWriteDescriptorSet wr[3]{};
    for (int k = 0; k < 3; k++) {
        wr[k].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        wr[k].dstSet = set;
        wr[k].dstBinding = uint32_t(k);
        wr[k].descriptorCount = 1;
        wr[k].descriptorType = k < 2 ? VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        if (k < 2) wr[k].pImageInfo = &ii[k];
        else wr[k].pBufferInfo = &bi;
    }
    vkUpdateDescriptorSets(R.device, 3, wr, 0, nullptr);
    transition_image(color, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                     VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
    VkRenderingAttachmentInfo attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    attachment.imageView = color->view;
    attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;  // every pixel is written
    attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    const VkExtent2D extent{color->extent.width, color->extent.height};
    VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
    rendering.renderArea.extent = extent;
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachments = &attachment;
    begin_pass(cmd, rendering, [&] { return color_pass(color->fmt.pixel, color->layout); });
    pass_state().rendering = true;
    pass_state().tracked = false;
    VkViewport viewport{0, 0, float(extent.width), float(extent.height), 0, 1};
    VkRect2D scissor{{0, 0}, extent};
    record::vkCmdSetViewport(cmd, 0, 1, &viewport);
    record::vkCmdSetScissor(cmd, 0, 1, &scissor);
    record::vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
    record::vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, S.layout, 0, 1, &set, 0, nullptr);
    record::vkCmdPushConstants(cmd, S.layout, kStages, 0, sizeof u, &u);
    record::vkCmdDraw(cmd, 3, 1, 0, 0);
    end_pass(cmd);
    pass_state().rendering = false;
    pass_state().tracked = false;
    mark_gpu_written(color);
}

}  // namespace gfxvk
