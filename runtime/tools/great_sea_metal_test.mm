// Great Sea Renderer shader validation (Metal) and backend parity: the MSL built from the shared body
// (gfx/great_sea.h) compiles, and on the GPU the grade of known colours matches the host's grade() (the
// reference the unit test checks). Skips (77) without a Metal device.
#import <Metal/Metal.h>
#include "gfx/great_sea.h"
#include "gfx/great_sea_soft.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>

using namespace great_sea;
int main() {
    @autoreleasepool {
        id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
        if (!dev) { std::puts("no Metal device: skipped"); return 77; }
        const std::string src = std::string(shader_msl_prefix()) + shader_common() + contact_shader() + shader_msl_main();
        NSError* err = nil;
        id<MTLLibrary> lib = [dev newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()] options:nil error:&err];
        if (!lib) { std::fprintf(stderr, "%s\n", err.localizedDescription.UTF8String); return 1; }
        const MTLPixelFormat fmt = MTLPixelFormatRGBA32Float;  // exact read-back (the game's targets are float too)
        MTLRenderPipelineDescriptor* pd = [MTLRenderPipelineDescriptor new];
        pd.vertexFunction = [lib newFunctionWithName:@"gs_vs"];
        pd.fragmentFunction = [lib newFunctionWithName:@"gs_fs"];
        pd.colorAttachments[0].pixelFormat = fmt;
        id<MTLRenderPipelineState> pipe = [dev newRenderPipelineStateWithDescriptor:pd error:&err];
        if (!pipe) { std::fprintf(stderr, "%s\n", err.localizedDescription.UTF8String); return 1; }
        // inputs: a row of display-encoded colours
        const int N = 8;
        const float colours[N][4] = {{0, 0, 0, 1}, {1, 1, 1, 1}, {0.5f, 0.5f, 0.5f, 1}, {0.94f, 0.78f, 0.66f, 1},
                                     {0.35f, 0.65f, 0.95f, 1}, {0.9f, 0.2f, 0.1f, 1}, {0.05f, 0.06f, 0.08f, 1}, {1, 0.9f, 0.2f, 1}};
        MTLTextureDescriptor* td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:N height:1 mipmapped:NO];
        td.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
        td.storageMode = MTLStorageModeShared;
        id<MTLTexture> in = [dev newTextureWithDescriptor:td], out = [dev newTextureWithDescriptor:td];
        [in replaceRegion:MTLRegionMake2D(0, 0, N, 1) mipmapLevel:0 withBytes:colours bytesPerRow:sizeof colours];
        for (int pid = 0; pid < kProfiles; pid++) {
            FrameInputs fi;  // no depth: the grade alone; debug 7 = grade only, without dither
            fi.debug = Debug::GradeOnly;
            Uniforms u;
            build_uniforms(profile(ProfileId(pid)), fi, u);
            id<MTLCommandBuffer> cb = [[dev newCommandQueue] commandBuffer];
            MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
            rp.colorAttachments[0].texture = out;
            rp.colorAttachments[0].loadAction = MTLLoadActionDontCare;
            rp.colorAttachments[0].storeAction = MTLStoreActionStore;
            id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:rp];
            [e setRenderPipelineState:pipe];
            [e setFragmentBytes:&u length:sizeof u atIndex:0];
            const SkyUniforms sky{};  // sky and air off: the grade alone
            [e setFragmentBytes:&sky length:sizeof sky atIndex:1];
            const SeaUniforms sea{};
            [e setFragmentBytes:&sea length:sizeof sea atIndex:2];
            [e setFragmentTexture:in atIndex:0];
            [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [e endEncoding];
            [cb commit];
            [cb waitUntilCompleted];
            float got[N][4];
            [out getBytes:got bytesPerRow:sizeof got fromRegion:MTLRegionMake2D(0, 0, N, 1) mipmapLevel:0];
            const Grade g = grade_of(u);
            for (int i = 0; i < N; i++) {
                float lin[3], graded[3];
                for (int k = 0; k < 3; k++) lin[k] = srgb_to_linear(colours[i][k]);
                grade(g, lin, graded);
                for (int k = 0; k < 3; k++) {
                    const float want = linear_to_srgb(graded[k]);
                    if (std::fabs(got[i][k] - want) > 2e-3f) {
                        std::fprintf(stderr, "profile %s colour %d channel %d: GPU %.5f host %.5f\n", profile_name(ProfileId(pid)), i, k,
                                     got[i][k], want);
                        return 1;
                    }
                }
                assert(got[i][3] == colours[i][3]);  // alpha is kept
            }
        }
        std::puts("great_sea MSL: compiled, GPU grade matches the host reference for every profile");
        // soft particles (great_sea_soft.h): a program in the translator's shape compiles with the fade
        std::string particle = R"(#include <metal_stdlib>
using namespace metal;
struct FragmentIn {
float4 position [[position]];
float4 passParameterSem0 [[user(locn0)]];
};
struct FragmentOut {
float4 passPixelColor0 [[color(0)]];
};
fragment FragmentOut main0(FragmentIn in [[stage_in]], float2 pointCoord [[point_coord]], bool frontFacing [[front_facing]], texture2d<float> tex0 [[texture(0)]], sampler samplr0 [[sampler(0)]]) {
FragmentOut out;
out.passPixelColor0 = tex0.sample(samplr0, in.passParameterSem0.xy) * in.passParameterSem0;
if (out.passPixelColor0.w < 0.01) discard_fragment();
return out;
}
)";
        if (!add_soft_fade(particle)) { std::fprintf(stderr, "soft fade: shape not found\n"); return 1; }
        id<MTLLibrary> plib = [dev newLibraryWithSource:[NSString stringWithUTF8String:particle.c_str()] options:nil error:&err];
        if (!plib) { std::fprintf(stderr, "soft fade: %s\n", err.localizedDescription.UTF8String); return 1; }
        std::puts("soft particles: the faded program compiles");
    }
    return 0;
}
