// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, Vulkan: the material tag (gfx/great_sea.h materials) written into a pixel shader's
// SPIR-V, as Metal writes it into the MSL text (great_sea::add_tag_write). Before every return of the entry
// point, colour output 0's alpha becomes the tag: a load of the output, an OpCompositeInsert of the tag
// constant at component 3, a store. Built like hud_coverage.h (same walk over the module).
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>

namespace great_sea_tags {

// false (words untouched) when the shader has no float vec4 output at location 0 or no return in main
inline bool add_tag_store(std::vector<uint32_t>& words, float tag) {
    enum : uint32_t {
        OpEntryPoint = 15, OpDecorate = 71, OpTypeFloat = 22, OpTypeVector = 23, OpTypePointer = 32, OpConstant = 43,
        OpVariable = 59, OpFunction = 54, OpFunctionEnd = 56, OpReturn = 253, OpLoad = 61, OpStore = 62,
        OpCompositeInsert = 82, DecLocation = 30, Output = 3, Fragment = 4,
    };
    if (words.size() < 5 || words[0] != 0x07230203) return false;
    struct Ins { size_t at; uint32_t op, n; };
    std::vector<Ins> ins;
    for (size_t at = 5; at < words.size();) {
        const uint32_t n = words[at] >> 16, op = words[at] & 0xFFFF;
        if (!n || at + n > words.size()) return false;
        ins.push_back({at, op, n});
        at += n;
    }
    auto w = [&](const Ins& i, uint32_t k) { return k < i.n ? words[i.at + k] : 0u; };
    const Ins* entry = nullptr;
    for (auto& i : ins)
        if (i.op == OpEntryPoint && w(i, 1) == Fragment) { entry = &i; break; }
    if (!entry) return false;
    const uint32_t mainFn = w(*entry, 2);
    // colour output 0: an Output variable decorated Location 0, a pointer to a 32-bit float vec4
    uint32_t out0 = 0, ptrType = 0;
    for (auto& i : ins) {
        if (i.op != OpDecorate || w(i, 2) != DecLocation || w(i, 3) != 0) continue;
        for (auto& v : ins)
            if (v.op == OpVariable && w(v, 2) == w(i, 1) && w(v, 3) == Output) { out0 = w(i, 1); ptrType = w(v, 1); }
    }
    if (!out0) return false;
    uint32_t vec4T = 0, floatT = 0;
    for (auto& i : ins)
        if (i.op == OpTypePointer && w(i, 1) == ptrType && w(i, 2) == Output) vec4T = w(i, 3);
    for (auto& i : ins)
        if (i.op == OpTypeVector && w(i, 1) == vec4T && w(i, 3) == 4) floatT = w(i, 2);
    bool isFloat = false;
    for (auto& i : ins)
        if (i.op == OpTypeFloat && w(i, 1) == floatT && w(i, 2) == 32) isFloat = true;
    if (!vec4T || !floatT || !isFloat) return false;
    uint32_t bound = words[3];
    const uint32_t tagId = bound++;
    uint32_t tagBits;
    std::memcpy(&tagBits, &tag, 4);
    std::vector<uint32_t> out(words.begin(), words.begin() + 5);
    out.reserve(words.size() + 64);
    bool globalsDone = false, inMain = false;
    size_t returns = 0;
    for (auto& i : ins) {
        if (i.op == OpFunction && !globalsDone) {
            globalsDone = true;
            out.insert(out.end(), {(4u << 16) | OpConstant, floatT, tagId, tagBits});
        }
        if (i.op == OpFunction) inMain = w(i, 2) == mainFn;
        if (inMain && i.op == OpReturn) {
            const uint32_t l = bound++, c = bound++;
            out.insert(out.end(), {(4u << 16) | OpLoad, vec4T, l, out0});
            out.insert(out.end(), {(6u << 16) | OpCompositeInsert, vec4T, c, tagId, l, 3u});
            out.insert(out.end(), {(3u << 16) | OpStore, out0, c});
            returns++;
        }
        out.insert(out.end(), words.begin() + i.at, words.begin() + i.at + i.n);
        if (i.op == OpFunctionEnd) inMain = false;
    }
    if (!globalsDone || !returns) return false;
    out[3] = bound;
    words.swap(out);
    return true;
}

}  // namespace great_sea_tags
