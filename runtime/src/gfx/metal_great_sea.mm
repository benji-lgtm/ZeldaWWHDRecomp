// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, Metal: the scene pass at the first TV layout (great_sea.h). The finished scene is
// copied aside (a blit), then one full-screen triangle reads the copy and the scene's depth and writes the
// treated picture back into the scene target, before the HUD is drawn into it.
#include "Cafe/HW/Latte/ISA/LatteReg.h"
#include "Cafe/HW/Latte/ISA/RegDefines.h"
#include "great_sea.h"
#include "metal.h"
#include "runtime.h"

#include <string>
#include <unordered_map>

namespace gfx {
void flush();

namespace {
struct State {
    id<MTLDevice> device = nil;
    id<MTLLibrary> lib = nil;
    std::unordered_map<NSUInteger, id<MTLRenderPipelineState>> pipes;  // by target pixel format
    id<MTLTexture> copy = nil;  // the scene as the game drew it (bounded: one, remade on a size or format change)
    bool failed = false;        // the shader did not compile: the pass stays off (logged once)
} G;

// an existing game surface (no lookup side effects): 2D, of guest size w x h (0: any); the newest written
Surface* find_surface(uint32_t addr, uint32_t w, uint32_t h, bool depth) {
    if (!addr) return nullptr;
    Surface* best = nullptr;
    auto range = R.surfaces.equal_range(addr);
    for (auto it = range.first; it != range.second; ++it) {
        Surface* s = it->second.get();
        if (s->isDepth != depth || !s->tex || s->tex.textureType != MTLTextureType2D || s->tex.mipmapLevelCount != 1) continue;
        if (w && (s->width != w || s->height != h)) continue;
        if (!best || s->writeSeq > best->writeSeq) best = s;
    }
    return best;
}

id<MTLRenderPipelineState> pipeline_for(MTLPixelFormat format) {
    if (G.device != R.device) {  // a new device: nothing of the old one is usable
        G = State{};
        G.device = R.device;
    }
    if (auto it = G.pipes.find(NSUInteger(format)); it != G.pipes.end()) return it->second;
    if (!G.lib) {
        const std::string src = std::string(great_sea::shader_msl_prefix()) + great_sea::shader_common() + great_sea::contact_shader() + great_sea::shader_msl_main();
        NSError* err = nil;
        G.lib = [R.device newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()] options:nil error:&err];
        if (!G.lib) {
            LOG("[greatsea] Metal shader failed: %s", err.localizedDescription.UTF8String);
            G.failed = true;
            return nil;
        }
    }
    MTLRenderPipelineDescriptor* pd = [MTLRenderPipelineDescriptor new];
    pd.vertexFunction = [G.lib newFunctionWithName:@"gs_vs"];
    pd.fragmentFunction = [G.lib newFunctionWithName:@"gs_fs"];
    pd.colorAttachments[0].pixelFormat = format;
    NSError* err = nil;
    id<MTLRenderPipelineState> p = [R.device newRenderPipelineStateWithDescriptor:pd error:&err];
    if (!p) LOG("[greatsea] Metal pipeline (format %d) failed: %s", int(format), err.localizedDescription.UTF8String);
    else LOG("[greatsea] Metal pipeline for format %d", int(format));
    G.pipes.emplace(NSUInteger(format), p);
    return p;
}

bool ensure_copy(id<MTLTexture> like) {
    if (G.copy && G.copy.pixelFormat == like.pixelFormat && G.copy.width == like.width && G.copy.height == like.height) return true;
    MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:like.pixelFormat width:like.width
                                                                                height:like.height mipmapped:NO];
    d.usage = MTLTextureUsageShaderRead;
    d.storageMode = MTLStorageModePrivate;
    G.copy = [R.device newTextureWithDescriptor:d];
    if (!G.copy) LOG("[greatsea] scene copy %lux%lu failed", (unsigned long)like.width, (unsigned long)like.height);
    return G.copy != nil;
}
}  // namespace

// render thread (OP_FRAMEGEN_LAYOUT): a layout root is about to be drawn into the bound colour target
void great_sea_scene(const uint32_t* regs) {
    if (!great_sea::scene_pass_active() || G.failed) return;
    const uint32_t guestW = regs[mmCB_COLOR0_TILE] & 0xFFFF, guestH = regs[mmCB_COLOR0_FRAG];
    if (!great_sea::is_tv_scene(guestW, guestH)) return;
    Surface* color = find_surface(regs[mmCB_COLOR0_BASE], guestW, guestH, false);
    if (!color || color->fmt.depth || color->fmt.kind != FormatInfo::FLOAT || color->fmt.compressed) return;
    // the scene's depth: the TV-sized depth buffer bound for the HUD, else the main 3D pass's
    Surface* depth = find_surface(regs[mmDB_DEPTH_BASE], 0, 0, true);
    auto fits = [&](Surface* d) { return d && d->tex.width == color->tex.width && d->tex.height == color->tex.height; };
    if (!fits(depth)) depth = find_surface(R.mainDepthAddr, 0, 0, true);
    if (!fits(depth)) depth = nullptr;
    great_sea::set_scene_target(color->addr);  // the target tagged draws write into from now on
    great_sea::Uniforms u;
    if (!great_sea::frame_uniforms(R.frame, guestW, guestH, uint32_t(color->tex.width), uint32_t(color->tex.height), depth != nullptr,
                                     R.tv.srgb.load(), true, u))
        return;
    great_sea::SeaUniforms sea;
    great_sea::frame_sea(sea);
    id<MTLRenderPipelineState> pipe = pipeline_for(color->tex.pixelFormat);
    if (!pipe || !ensure_copy(color->tex)) return;
    const bool timed = great_sea::timing();
    if (timed) flush();
    else end_encoder();  // the target is read and written: no pass may hold it
    id<MTLCommandBuffer> cb = command_buffer();
    id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
    [blit copyFromTexture:color->tex toTexture:G.copy];
    [blit endEncoding];
    MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
    rp.colorAttachments[0].texture = color->tex;
    rp.colorAttachments[0].loadAction = MTLLoadActionDontCare;  // every pixel is written
    rp.colorAttachments[0].storeAction = MTLStoreActionStore;
    id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:rp];
    [e setRenderPipelineState:pipe];
    [e setFragmentBytes:&u length:sizeof u atIndex:0];
    [e setFragmentBytes:&great_sea::sky_uniforms() length:sizeof(great_sea::SkyUniforms) atIndex:1];  // sky and air
    [e setFragmentBytes:&sea length:sizeof sea atIndex:2];  // the sea
    [e setFragmentBytes:&great_sea::cinema_uniforms() length:sizeof(great_sea::CinemaUniforms) atIndex:3];  // the cinematic camera
    [e setFragmentTexture:G.copy atIndex:0];
    [e setFragmentTexture:depth ? depth->tex : nil atIndex:1];
    [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [e endEncoding];
    mark_gpu_written(color);
    if (timed) {
        void pool_retire(id<MTLCommandBuffer> cmd);
        pool_retire(cb);
        [cb addCompletedHandler:^(id<MTLCommandBuffer> b) { great_sea::report_gpu_time(b.GPUEndTime - b.GPUStartTime); }];
        [cb commit];
        R.cmd = nil;
    }
}

}  // namespace gfx
