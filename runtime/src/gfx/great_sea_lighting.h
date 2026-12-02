// Great Sea Renderer: better light inside the game's own character shaders (tagged variants only): the MSL
// rewrite (Metal) and the same on the GLSL the Vulkan backend compiles (add_character_lighting_glsl).
//
// What the translated character programs compute (Outset Island, every program the material rule calls
// Character; evidence in docs/great-sea-renderer/status.md "Character light"):
//   ramp   = tex5(float2(Sem11.x * tex3(screen).x, Sem11.y)).x   the toon ramp: Sem11.x is the vertex light
//            term (a smooth 0..1 wrap of N.L), tex3 the screen-space self shadow, Sem11.y the ramp's row
//   L      = clamp(tex2(proj Sem8).x + cb2.y) * ramp               light amount (tex2: projected light map)
//   light  = mix(Sem5.rgb, cb0.rgb, L) + cb3.y * tex0(screen)     Sem5 = shade colour (per vertex),
//            cb0 = the sun's colour (remapped[0]), tex0 = the upsampled point-light buffer
//   colour = light * (albedo(tex4 at Sem10) + Sem2.rgb * pow(1 + N.V, Sem2.w) * Sem6.w)   (the game's rim)
//   out    = mix(colour, Sem3.rgb, Sem3.w)                          fog
// N = Sem7.xyz, V = Sem6.xyz: view space (facing surfaces N.z ~ -1, up +y).
// The rewrite keys on that structure by interpolant semantics (stable across programs; the registers they
// land in are not):
//   - the ramp sample becomes a widened lookup: a soft but still stepped terminator;
//   - the shade colour leans toward the sky, with a warm bounce on surfaces facing the ground;
//   - the lit side takes the sun's own colour (warmer; follows the time of day through cb0) and falls off
//     across the form (wrapped light);
//   - a cel rim band on the sun side of the silhouette.
// The strength (the Characters control, 0..2; 0 = the game's light exactly) comes from one float4 bound at
// kLightBuffer while the tagged variant draws (Metal), or is a constant of the compiled variant (Vulkan: game
// draws have no push constants; set_character_strength). Any pattern not found: the source stays as it was.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <regex>
#include <string>

namespace great_sea {

constexpr int kLightBuffer = 30;  // fragment buffer index of the light parameters (float4: strength, 0, 0, 0)

inline const char* character_light_helpers() {
    return R"msl(
// Great Sea character light (great_sea_lighting.h)
template<typename T> float4 gs_ramp(T tex, sampler s, float2 uv, float lodBias, float k) {
    float4 c = tex.sample(s, uv, bias(lodBias));
    float d = min(0.08 * k, 0.16);  // half-width of the softened step, in ramp coordinates
    if (d <= 0.0) return c;
    float e = 0.5 / float(max(tex.get_width(), 1u));
    float lo = min(uv.x, e), hi = max(uv.x, 1.0 - e);  // never sample past the ramp's ends (repeat samplers)
    c += tex.sample(s, float2(clamp(uv.x - d, lo, hi), uv.y), bias(lodBias));
    c += tex.sample(s, float2(clamp(uv.x - 0.5 * d, lo, hi), uv.y), bias(lodBias));
    c += tex.sample(s, float2(clamp(uv.x + 0.5 * d, lo, hi), uv.y), bias(lodBias));
    c += tex.sample(s, float2(clamp(uv.x + d, lo, hi), uv.y), bias(lodBias));
    return c * 0.2;
}
float3 gs_unit(float3 v) { return v * rsqrt(max(dot(v, v), 1e-12)); }
float4 gs_shade_colour(float4 shade, float4 n, float k) {
    float l = dot(shade.xyz, float3(0.2126, 0.7152, 0.0722));
    float3 sky = float3(0.62, 0.93, 1.62);  // sky blue, luma ~1: the shaded side takes the sky's hue, not darkness
    float3 c = mix(shade.xyz, l * sky, min(0.7 * k, 0.9));
    float down = clamp(-gs_unit(n.xyz).y, 0.0, 1.0);
    c += float3(1.0, 0.78, 0.52) * l * min(0.24 * k, 0.45) * (0.3 + 0.7 * down);  // warm bounce from the ground
    return float4(c, shade.w);
}
float3 gs_char_light(float3 c, float4 n, float4 v, bool view, float wrap, float ramp, float3 sun, float k) {
    if (k <= 0.0) return c;
    float lit = clamp(ramp, 0.0, 1.0);
    float sl = max(dot(sun, float3(0.2126, 0.7152, 0.0722)), 1e-4);
    float3 warm = mix(clamp(sun / sl, 0.5, 1.6), float3(1.14, 1.0, 0.82), 0.5);  // the sun's hue, leaning warm
    float3 g = mix(float3(1.0), warm, min(0.7 * k, 1.0) * lit);
    g *= 1.0 - min(0.22 * k, 0.4) * lit * (1.0 - smoothstep(0.45, 1.0, wrap));  // wrapped falloff across the form
    c *= g;
    if (view) {  // a cel band at the silhouette, on the side the sun reaches
        float f = 1.0 + dot(gs_unit(n.xyz), gs_unit(v.xyz));
        float band = smoothstep(0.42, 0.6, f) * smoothstep(0.40, 0.62, wrap) * lit;
        c += (c * 0.55 + warm * sl * 0.2) * band * min(1.0 * k, 1.6);
    }
    return c;
}
)msl";
}

// The rewrite of one translated character program (MSL). `debug` (WWHD_GREAT_SEA_LIGHT_DEBUG, 0 = off)
// replaces the colour by an interpolant for checking the reading above. False: unchanged.
inline bool add_character_lighting(std::string& original, int debug = 0) {
    std::string src = original;  // the original stays untouched unless every step applies
    for (const char* sem : {"passParameterSem5 ", "passParameterSem7 ", "passParameterSem11 "})
        if (src.find(std::string("float4 ") + sem) == std::string::npos) return false;
    // V (Sem6) comes with the game's own rim; the programs without it get no rim band
    const bool view = src.find("float4 passParameterSem6 ") != std::string::npos;
    const std::string entry = "constant SupportBuffer& supportBuffer [[buffer(0)]]";
    const std::string decl = "FragmentOut out;";  // (the translator ends this line with CRLF)
    const std::string ret = "return out;";
    const std::string fn = "fragment FragmentOut main0(";
    if (src.find(entry) == std::string::npos || src.find(decl) == std::string::npos || src.find(fn) == std::string::npos ||
        src.find(ret) == std::string::npos)
        return false;
    std::smatch m;
    // the register the ramp coordinate (Sem11) lands in
    static const std::regex sem11(R"((R\d+)f = in\.passParameterSem11;)");
    if (!std::regex_search(src, m, sem11)) return false;
    const std::string r = m[1].str();
    // the ramp sample: a 2D sample at that register's xy whose first channel is kept
    const std::regex ramp("(R\\d+)f\\.(x[yzw]*) = \\(tex(\\d+)\\.sample\\(samplr\\3, float2\\(" + r + "f\\.x," + r +
                          "f\\.y\\), bias\\(supportBuffer\\.tex\\3LodBias\\)\\)\\.(x[yzw]*)\\);");
    auto it = std::sregex_iterator(src.begin(), src.end(), ramp);
    if (it == std::sregex_iterator() || std::next(it) != std::sregex_iterator()) return false;
    m = *it;
    const std::string u = m[3].str();
    std::string rampNew = m[1].str() + "f." + m[2].str() + " = (gs_ramp(tex" + u + ", samplr" + u + ", float2(" + r + "f.x," + r +
                          "f.y), supportBuffer.tex" + u + "LodBias, gsLight.x)." + m[4].str() + "); gsRamp = " + m[1].str() + "f.x;";
    src.replace(m.position(0), m.length(0), rampNew);
    // the shade colour (Sem5): read once
    static const std::regex sem5(R"((R\d+)f = in\.passParameterSem5;)");
    if (!std::regex_search(src, m, sem5)) return false;
    const std::string s5 = m[1].str();
    src.replace(m.position(0), m.length(0), s5 + "f = gs_shade_colour(in.passParameterSem5, in.passParameterSem7, gsLight.x);");
    // the sun's colour: the uniform the shade colour is mixed toward (cb - Sem5.x); white when not found
    std::string sun = "float3(1.0)";
    const std::regex mixTo("-\\(" + s5 + "f\\.x\\) \\+ as_type<float>\\(supportBuffer\\.remapped\\[(\\d+)\\]\\.x\\)");
    if (std::regex_search(src, m, mixTo)) sun = "as_type<float3>(supportBuffer.remapped[" + m[1].str() + "].xyz)";
    // the parameters, the ramp value, the helpers, the light before every return
    src.replace(src.find(entry), entry.size(), entry + ", constant float4& gsLight [[buffer(" + std::to_string(kLightBuffer) + ")]]");
    src.replace(src.find(decl), decl.size(), decl + " float gsRamp = 1.0;");
    src.insert(src.find(fn), character_light_helpers());
    std::string light = std::string("out.passPixelColor0.xyz = gs_char_light(out.passPixelColor0.xyz, in.passParameterSem7, ") +
                        (view ? "in.passParameterSem6, true" : "float4(0.0), false") + ", in.passParameterSem11.x, gsRamp, " + sun +
                        ", gsLight.x);\n";
    switch (debug) {
        case 1: light = "out.passPixelColor0.xyz = normalize(in.passParameterSem7.xyz) * 0.5 + 0.5;\n"; break;
        case 2: light = "out.passPixelColor0.xyz = float3(in.passParameterSem11.x, in.passParameterSem11.y, 0.0);\n"; break;
        case 3: if (view) light = "out.passPixelColor0.xyz = normalize(in.passParameterSem6.xyz) * 0.5 + 0.5;\n"; break;
        case 4: light = "out.passPixelColor0.xyz = in.passParameterSem5.xyz;\n"; break;
        case 5: light = "out.passPixelColor0.xyz = float3(gsRamp);\n"; break;
        case 6: light = "out.passPixelColor0.xyz = " + sun + ";\n"; break;
        default: break;
    }
    std::string out;
    size_t at = 0;
    for (size_t p = src.find(ret); p != std::string::npos; p = src.find(ret, p + ret.size())) {
        out.append(src, at, p - at);
        out += light;
        at = p;
    }
    out.append(src, at, std::string::npos);
    original.swap(out);
    return true;
}

// ---------------------------------------------------------------- GLSL (Vulkan)
// The same light on the Latte decompiler's GLSL: the interpolants are globals (passParameterSemN), uniforms
// intBitsToFloat(uf_remappedPS[i]), samples texture(textureUnitPSn, uv[,uf_texnLodBias]), and main ends by
// writing passPixelColor0 once (no return). The strength is the constant gsK (set_character_strength).
inline const char* character_light_helpers_glsl() {
    return R"glsl(
// Great Sea character light (great_sea_lighting.h)
const float gsK = 1.0;
vec4 gs_ramp(sampler2D tex, vec2 uv, float lodBias, float k) {
    vec4 c = texture(tex, uv, lodBias);
    float d = min(0.08 * k, 0.16);  // half-width of the softened step, in ramp coordinates
    if (d <= 0.0) return c;
    float e = 0.5 / float(max(textureSize(tex, 0).x, 1));
    float lo = min(uv.x, e), hi = max(uv.x, 1.0 - e);  // never sample past the ramp's ends (repeat samplers)
    c += texture(tex, vec2(clamp(uv.x - d, lo, hi), uv.y), lodBias);
    c += texture(tex, vec2(clamp(uv.x - 0.5 * d, lo, hi), uv.y), lodBias);
    c += texture(tex, vec2(clamp(uv.x + 0.5 * d, lo, hi), uv.y), lodBias);
    c += texture(tex, vec2(clamp(uv.x + d, lo, hi), uv.y), lodBias);
    return c * 0.2;
}
vec3 gs_unit(vec3 v) { return v * inversesqrt(max(dot(v, v), 1e-12)); }
vec4 gs_shade_colour(vec4 shade, vec4 n, float k) {
    float l = dot(shade.xyz, vec3(0.2126, 0.7152, 0.0722));
    vec3 sky = vec3(0.62, 0.93, 1.62);
    vec3 c = mix(shade.xyz, l * sky, min(0.7 * k, 0.9));
    float down = clamp(-gs_unit(n.xyz).y, 0.0, 1.0);
    c += vec3(1.0, 0.78, 0.52) * l * min(0.24 * k, 0.45) * (0.3 + 0.7 * down);
    return vec4(c, shade.w);
}
vec3 gs_char_light(vec3 c, vec4 n, vec4 v, bool view, float wrap, float ramp, vec3 sun, float k) {
    if (k <= 0.0) return c;
    float lit = clamp(ramp, 0.0, 1.0);
    float sl = max(dot(sun, vec3(0.2126, 0.7152, 0.0722)), 1e-4);
    vec3 warm = mix(clamp(sun / sl, 0.5, 1.6), vec3(1.14, 1.0, 0.82), 0.5);
    vec3 g = mix(vec3(1.0), warm, min(0.7 * k, 1.0) * lit);
    g *= 1.0 - min(0.22 * k, 0.4) * lit * (1.0 - smoothstep(0.45, 1.0, wrap));
    c *= g;
    if (view) {
        float f = 1.0 + dot(gs_unit(n.xyz), gs_unit(v.xyz));
        float band = smoothstep(0.42, 0.6, f) * smoothstep(0.40, 0.62, wrap) * lit;
        c += (c * 0.55 + warm * sl * 0.2) * band * min(1.0 * k, 1.6);
    }
    return c;
}
)glsl";
}

// the GLSL rewrite (the steps of add_character_lighting); false: unchanged
inline bool add_character_lighting_glsl(std::string& original, int debug = 0) {
    std::string src = original;
    for (const char* sem : {"passParameterSem5;", "passParameterSem7;", "passParameterSem11;"})
        if (src.find(std::string("in vec4 ") + sem) == std::string::npos) return false;
    const bool view = src.find("in vec4 passParameterSem6;") != std::string::npos;
    const std::string fn = "void main()", out0 = "\npassPixelColor0 = ";
    const size_t main = src.find(fn), body = main == std::string::npos ? main : src.find('{', main);
    const size_t write = src.find(out0);
    if (body == std::string::npos || write == std::string::npos || write < body || src.find(out0, write + 1) != std::string::npos)
        return false;
    std::smatch m;
    static const std::regex sem11(R"((R\d+)f = passParameterSem11;)");
    if (!std::regex_search(src, m, sem11)) return false;
    const std::string r = m[1].str();
    const std::regex ramp("(R\\d+)f\\.(x[yzw]*) = \\(texture\\(textureUnitPS(\\d+), vec2\\(" + r + "f\\.x," + r +
                          "f\\.y\\)(,uf_tex\\3LodBias)?\\)\\.(x[yzw]*)\\);");
    auto it = std::sregex_iterator(src.begin(), src.end(), ramp);
    if (it == std::sregex_iterator() || std::next(it) != std::sregex_iterator()) return false;
    m = *it;
    const std::string u = m[3].str(), bias = m[4].matched ? "uf_tex" + u + "LodBias" : "0.0";
    src.replace(m.position(0), m.length(0), m[1].str() + "f." + m[2].str() + " = (gs_ramp(textureUnitPS" + u + ", vec2(" + r + "f.x," + r +
                "f.y), " + bias + ", gsK)." + m[5].str() + "); gsRamp = " + m[1].str() + "f.x;");
    static const std::regex sem5(R"((R\d+)f = passParameterSem5;)");
    if (!std::regex_search(src, m, sem5)) return false;
    const std::string s5 = m[1].str();
    src.replace(m.position(0), m.length(0), s5 + "f = gs_shade_colour(passParameterSem5, passParameterSem7, gsK);");
    std::string sun = "vec3(1.0)";
    const std::regex mixTo("-\\(" + s5 + "f\\.x\\) \\+ intBitsToFloat\\(uf_remappedPS\\[(\\d+)\\]\\.x\\)");
    if (std::regex_search(src, m, mixTo)) sun = "intBitsToFloat(uf_remappedPS[" + m[1].str() + "].xyz)";
    std::string light = std::string("passPixelColor0.xyz = gs_char_light(passPixelColor0.xyz, passParameterSem7, ") +
                        (view ? "passParameterSem6, true" : "vec4(0.0), false") + ", passParameterSem11.x, gsRamp, " + sun + ", gsK);\n";
    switch (debug) {
        case 1: light = "passPixelColor0.xyz = normalize(passParameterSem7.xyz) * 0.5 + 0.5;\n"; break;
        case 2: light = "passPixelColor0.xyz = vec3(passParameterSem11.x, passParameterSem11.y, 0.0);\n"; break;
        case 3: if (view) light = "passPixelColor0.xyz = normalize(passParameterSem6.xyz) * 0.5 + 0.5;\n"; break;
        case 4: light = "passPixelColor0.xyz = passParameterSem5.xyz;\n"; break;
        case 5: light = "passPixelColor0.xyz = vec3(gsRamp);\n"; break;
        case 6: light = "passPixelColor0.xyz = " + sun + ";\n"; break;
        default: break;
    }
    // after the colour write (positions found again: the replacements above moved them)
    const size_t w = src.find(out0), end = src.find('\n', src.find(';', w));  // (the decompiler ends lines with CRLF)
    if (end == std::string::npos) return false;
    src.insert(end + 1, light);
    src.insert(src.find('{', src.find(fn)) + 1, "\nfloat gsRamp = 1.0;");
    src.insert(src.find(fn), character_light_helpers_glsl());
    original.swap(src);
    return true;
}

// the variant's strength (Characters, 0..2) in the text add_character_lighting_glsl made; false: not such a text
inline bool set_character_strength(std::string& src, float k) {
    const std::string decl = "const float gsK = 1.0;";
    const size_t at = src.find(decl);
    if (at == std::string::npos) return false;
    const int t = int(std::lround(std::clamp(k, 0.0f, 4.0f) * 1000.0f));  // thousandths: no locale's decimal comma
    char v[48];
    std::snprintf(v, sizeof v, "const float gsK = %d.%03d;", t / 1000, t % 1000);
    src.replace(at, decl.size(), v);
    return true;
}

}  // namespace great_sea
