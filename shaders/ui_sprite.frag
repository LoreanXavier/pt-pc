#version 460
#extension GL_EXT_nonuniform_qualifier : require

layout(location = 0) in vec2 in_uv;
layout(location = 1) in vec4 in_color;
layout(location = 2) flat in uint in_draw;

layout(location = 0) out vec4 out_color;

struct UiDraw {
    uvec4 textures;
    vec4 m[7];
    vec4 screen;
    vec4 extra;
    vec4 extra2;
};

layout(push_constant) uniform UiPush {
    vec2 inverse_extent;
    uint draw;
} push;

#include "bindless.glsl"
layout(set = 0, binding = 0) uniform PT_TEXTURE2D_ARRAY textures[];
layout(std430, set = 1, binding = 0) readonly buffer UiDraws {
    UiDraw draws[];
};
layout(set = 1, binding = 1) uniform sampler2D scene_color;

vec4 Sample(uint packed, vec2 uv) {
    uint index = packed & 0x3FFFFFFFu;
    vec2 size = vec2(textureSize(PT_TEX2D(index), 0));
    float lod = log2(max(max(length(dFdx(uv) * size), length(dFdy(uv) * size)), 1e-6));
    if ((packed & 0xC0000000u) != 0u) {
        vec2 half_texel = 0.5 / vec2(textureSize(PT_TEX2D(index), 0));
        if ((packed & 0x80000000u) != 0u) {
            uv.x = clamp(uv.x, half_texel.x, 1.0 - half_texel.x);
        }
        if ((packed & 0x40000000u) != 0u) {
            uv.y = clamp(uv.y, half_texel.y, 1.0 - half_texel.y);
        }
    }
    return textureLod(PT_TEX2D(index), uv, lod);
}

vec4 ShadeMaterial(UiDraw d) {
    vec2 base_uv = (in_uv - d.m[0].xy) * d.m[1].xy + d.m[0].xy + d.m[0].zw;
    vec2 layer_uv = (in_uv - d.m[1].zw) * d.m[2].zw + d.m[1].zw + d.m[2].xy;
    vec2 mask_uv = (in_uv - d.m[3].xy) * d.m[4].xy + d.m[3].xy + d.m[3].zw;
    vec2 screen = (gl_FragCoord.xy - d.screen.xy) * d.screen.z;
    vec2 screen_uv = (screen - d.m[4].zw) * d.m[5].zw + d.m[4].zw + d.m[5].xy;
    vec4 base = Sample(d.textures.x, base_uv);
    vec4 layer = Sample(d.textures.y, layer_uv);
    vec4 mask = Sample(d.textures.z, mask_uv);
    vec4 noise = Sample(d.textures.w, screen_uv);
    vec3 rgb = clamp(mix(base.rgb, layer.rgb, d.m[6].y), 0.0, 1.0) * in_color.rgb;
    float alpha = clamp(mix(base.a, layer.a, d.m[6].y), 0.0, 1.0) * (d.m[6].z * (mask.g - 1.0) + 1.0);
    alpha = clamp(alpha * (d.m[6].w * (noise.g - 1.0) + 1.0), 0.0, 1.0) * in_color.a;
    return vec4(rgb, alpha);
}

vec4 ShadeText(UiDraw d) {
    float coverage = Sample(d.textures.x, in_uv).r;
    return vec4(in_color.rgb, coverage * in_color.a);
}

float GlyphCoverage(UiDraw d, vec2 uv) {
    bvec4 inside = bvec4(greaterThanEqual(uv, in_color.xy), lessThanEqual(uv, in_color.zw));
    return all(inside) ? Sample(d.textures.x, uv).r : 0.0;
}

vec4 ShadeBorder(UiDraw d) {
    vec2 dx = dFdxFine(in_uv) * d.extra.z;
    vec2 dy = dFdyFine(in_uv) * d.extra.z;
    vec2 lo = -d.extra.xy;
    vec2 hi = d.extra.xy;
    vec2 px = dFdxFine(in_uv) * 0.3;
    vec2 py = dFdyFine(in_uv) * 0.3;
    float center = (GlyphCoverage(d, in_uv) + GlyphCoverage(d, in_uv + px + py) + GlyphCoverage(d, in_uv + px - py) + GlyphCoverage(d, in_uv - px + py) +
                    GlyphCoverage(d, in_uv - px - py)) * 0.2;
    center = max(center, GlyphCoverage(d, in_uv) * 0.85);
    float reach = 0.0;
    for (int i = 0; i < 12; ++i) {
        float a = float(i) * 0.52359878;
        vec2 dir = cos(a) * dx + sin(a) * dy;
        reach = max(reach, GlyphCoverage(d, in_uv + clamp(1.2 * dir, lo, hi)));
        if ((i & 1) == 0) reach = max(reach, GlyphCoverage(d, in_uv + clamp(0.6 * dir, lo, hi)));
    }
    float rim = smoothstep(0.0, 0.55, reach);
    float ink = smoothstep(0.18, 0.62, center);
    float alpha = 1.0 - (1.0 - ink) * (1.0 - rim);
    return vec4(vec3(ink / max(alpha, 0.0001)), alpha);
}

vec3 SceneDisplay(vec2 uv, UiDraw d) {
    vec3 hdr = texture(scene_color, uv).rgb * d.extra2.x;
    return pow(clamp(hdr, 0.0, 1.0), vec3(1.0 / max(d.extra2.y, 0.001)));
}

vec4 ShadeNoise(UiDraw d) {
    float phase = d.extra.x;
    float across = d.extra2.z > 0.0 ? d.extra2.z : 1.0;
    vec2 noise_uv = vec2((in_uv.x - 0.5) * across + 0.5, in_uv.y);
    vec4 normal = Sample(d.textures.y, vec2(phase + noise_uv.x, d.extra.y + noise_uv.y));
    vec2 uv = clamp(in_uv + vec2((-0.001 + normal.w * 0.002) / across, -0.03 + normal.y * 0.06), vec2(0.0), vec2(1.0));
    vec3 screen = SceneDisplay(uv, d);
    float noise = Sample(d.textures.x, vec2(phase + noise_uv.x, noise_uv.y)).x;
    vec3 rgb;
    rgb.r = clamp(clamp(d.extra.z * 0.4 + (noise - screen.r) * 0.1 + screen.r, 0.0, 1.0) * in_color.r, 0.0, 1.0);
    rgb.g = clamp(((noise - screen.g) * 0.1 + screen.g) * in_color.g, 0.0, 1.0);
    rgb.b = clamp(((noise - screen.b) * 0.1 + screen.b) * in_color.b, 0.0, 1.0);
    return vec4(rgb, clamp(d.extra.w * in_color.a, 0.0, 1.0));
}

vec4 ShadeString(UiDraw d) {
    vec4 t = Sample(d.textures.x, d.extra.xy + in_uv);
    vec3 c = clamp(0.1 * in_color.rgb, 0.0, 1.0);
    vec3 encoded = mix(1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, 12.92 * c, lessThanEqual(c, vec3(0.0031308)));
    return vec4(encoded, clamp(d.extra.w * t.a * in_color.a, 0.0, 1.0));
}

float FilmPoint(ivec2 p, uint frame) {
    uint n = uint(p.x) * 1597334677u ^ uint(p.y) * 3812015801u ^ frame * 2798796415u;
    n = (n ^ (n >> 15)) * 2246822519u;
    n = (n ^ (n >> 13)) * 3266489917u;
    n ^= n >> 16;
    return (float(n & 0xFFFFu) + float(n >> 16)) / 65535.0 - 1.0;
}

float Film(UiDraw d, uint more) {
    vec2 p = (gl_FragCoord.xy - d.extra2.xy) * d.extra.z + 64.0;
    ivec2 i = ivec2(floor(p));
    vec2 f = fract(p);
    uint frame = uint(d.extra.y) * 4u + more;
    float v = mix(mix(FilmPoint(i, frame), FilmPoint(i + ivec2(1, 0), frame), f.x),
                  mix(FilmPoint(i + ivec2(0, 1), frame), FilmPoint(i + ivec2(1, 1), frame), f.x), f.y);
    return v * 2.45 * 1.4;
}

vec4 ShadeForest(UiDraw d) {
    vec4 t = Sample(d.textures.x, in_uv);
    vec3 rgb = (t.rgb + in_color.a * vec3(0.8, 0.95, 1.0)) * in_color.rgb;
    if (d.extra.x > 0.0) rgb += Film(d, 0u) * d.extra.x;
    return vec4(clamp(rgb, 0.0, 1.0), t.a * d.extra.w);
}

vec4 ShadeForestGhost(UiDraw d) {
    vec3 g = mix(Sample(d.textures.x, in_uv).rgb, Sample(d.textures.x, in_uv + d.m[0].xy).rgb, d.m[0].z);
    vec4 place = Sample(d.textures.y, in_color.xy);
    float q = clamp(d.m[1].x + d.m[1].y * in_color.y, 0.0, 1.0);
    float tone = g.r * 1.25;
    float hair = 0.158 + 0.015 * (1.0 - q);
    float t = clamp(pow(max(tone - hair, 0.0) / (d.m[0].w * (0.80 + 0.26 * q) - hair), 0.8), 0.0, 1.0);
    vec3 cloth = mix(vec3(0.84, 0.98, 0.97), vec3(0.90, 0.98, 1.10), q);
    vec3 rgb = tone * mix(vec3(0.88, 1.0, 1.08), cloth, t) * mix(d.m[1].w, d.m[1].z, t);
    rgb = mix(rgb, place.rgb, g.b * 0.62 * 0.95 + 0.05);
    vec3 speck = vec3(Film(d, 1u), Film(d, 2u), Film(d, 3u));
    rgb += (speck.x * d.extra.x + speck * d.extra.x * 0.53) * (1.0 - 0.35 * t);
    rgb *= in_color.z * vec3(0.86, 0.98, 1.05);
    vec2 inside = step(vec2(0.0), in_color.xy) * step(in_color.xy, vec2(1.0));
    return vec4(clamp(rgb, 0.0, 1.0), g.g * place.a * smoothstep(0.0, 0.05, q) * inside.x * inside.y * in_color.a);
}

void main() {
    UiDraw d = draws[in_draw];
    uint mode = uint(d.screen.w + 0.5);
    if (mode == 1u) {
        out_color = ShadeText(d);
    } else if (mode == 2u) {
        out_color = ShadeNoise(d);
    } else if (mode == 3u) {
        out_color = ShadeString(d);
    } else if (mode == 4u) {
        out_color = in_color;
    } else if (mode == 5u) {
        out_color = ShadeBorder(d);
    } else if (mode == 6u) {
        out_color = ShadeForest(d);
    } else if (mode == 7u) {
        out_color = ShadeForestGhost(d);
    } else {
        out_color = ShadeMaterial(d);
    }
}
