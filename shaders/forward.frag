#version 460
#include "common.glsl"
#include "lighting.glsl"

layout(location = 0) in vec2 in_uv0;
layout(location = 1) in vec2 in_uv1;
layout(location = 2) in vec4 in_color;
layout(location = 3) in vec3 in_tangent;
layout(location = 4) in vec3 in_bitangent;
layout(location = 5) in vec3 in_normal;
layout(location = 6) in vec3 in_view_position;
layout(location = 7) in vec3 in_world;

layout(push_constant) uniform DrawPush {
    mat4 model;
    uvec4 ids;
    vec4 tint;
    vec4 aux0;
    vec4 aux1;
} draw;

layout(location = 0) out vec4 out_color;

float g_mip_bias = 0.0;

vec4 Tex(uint index, vec2 uv) {
    return texture(PT_TEX2D(index), uv, g_mip_bias);
}

vec4 ForwardOut(vec3 encoded_premultiplied, float a) {
    if ((draw.ids.z & 0x80u) != 0u) {
        return vec4(encoded_premultiplied, a);
    }
    return vec4(SrgbDecode(encoded_premultiplied), a);
}

vec4 GammaSource(vec3 c, float a) {
    vec3 encoded = SrgbEncode(max(c, vec3(0.0))) * a;
    return ForwardOut(HdrOutput() ? encoded : min(encoded, vec3(1.0)), a);
}

float GlowCourse(int course, float phase, float time, out float strength) {
    const float tau = 6.2831853;
    if (course == 1) {
        float t = fract(time * 0.95 - phase * 0.55);
        float beat = exp(-pow((t - 0.10) * 13.0, 2.0)) + 0.62 * exp(-pow((t - 0.32) * 11.0, 2.0));
        strength = 0.16 + 1.05 * beat;
        return Saturate(beat);
    }
    if (course == 2) {
        float tick = floor(time * 18.0);
        float row = fract(sin(phase * 91.7 + tick * 12.9898) * 43758.5453);
        float roll = exp(-pow((fract(phase - time * 0.31) - 0.5) * 9.0, 2.0));
        float drop = step(0.965, fract(sin(floor(time * 7.0) * 78.233) * 24634.6345));
        strength = (0.62 + 0.30 * row + 0.55 * roll) * (1.0 - 0.75 * drop);
        return Saturate(0.75 * roll + 0.25 * row);
    }
    if (course == 3) {
        strength = 0.90 + 0.10 * sin(time * 1.7 + phase * tau);
        return 0.5 + 0.5 * sin(phase * tau * 2.0);
    }
    float swell = 0.5 + 0.5 * sin(tau * (phase * 2.0 - time * 0.27));
    strength = 0.38 + 0.80 * swell * swell;
    return swell;
}

float SoftBox(vec3 r, vec3 middle, vec3 up, vec2 half_size, float soft) {
    vec3 z = normalize(middle);
    vec3 x = normalize(cross(up, z));
    vec3 y = cross(z, x);
    float d = dot(r, z);
    if (d <= 0.02) {
        return 0.0;
    }
    vec2 p = abs(vec2(dot(r, x), dot(r, y))) / d;
    vec2 k = 1.0 - smoothstep(half_size - soft * 0.5, half_size + soft, p);
    vec2 area = half_size / (half_size + 0.55 * soft);
    return k.x * k.y * area.x * area.y;
}

vec3 WeaponSurroundings(vec3 r, float roughness, bool studio) {
    float soft = 0.05 + 1.5 * roughness * roughness;
    if (studio) {
        vec3 c = vec3(0.030, 0.033, 0.040) + vec3(0.075, 0.080, 0.092) * smoothstep(-0.5, 1.0, r.y);
        c += vec3(1.00, 0.97, 0.92) * 0.80 * SoftBox(r, vec3(-0.75, 0.95, -0.85), vec3(0.0, 1.0, 0.0), vec2(0.62, 0.30), soft + 0.45);
        c += vec3(0.95, 0.97, 1.00) * 0.34 * SoftBox(r, vec3(-0.12, 0.20, -1.0), vec3(0.0, 1.0, 0.0), vec2(0.80, 0.20), soft + 0.20);
        c += vec3(0.72, 0.84, 1.00) * 0.80 * SoftBox(r, vec3(1.0, 0.22, -0.55), vec3(0.0, 1.0, 0.0), vec2(0.13, 0.95), soft + 0.06);
        c += vec3(0.95, 0.97, 1.00) * 0.90 * SoftBox(r, vec3(0.1, 1.0, 0.45), vec3(0.0, 0.0, 1.0), vec2(1.3, 0.16), soft);
        c += vec3(1.00, 0.86, 0.70) * 0.22 * SoftBox(r, vec3(-0.3, -1.0, -0.55), vec3(0.0, 0.0, 1.0), vec2(0.9, 0.35), soft);
        return c;
    }
    vec3 c = mix(vec3(0.050, 0.046, 0.040), vec3(0.055, 0.075, 0.105), smoothstep(-0.25, 0.35, r.y));
    float haze = exp(-pow((r.y - 0.06) * (3.6 - 2.0 * roughness), 2.0));
    c += vec3(0.170, 0.115, 0.060) * haze;
    for (int i = 0; i < 6; ++i) {
        float a = 0.45 + 1.0472 * float(i) + 0.23 * sin(float(i) * 2.4);
        float h = 0.30 + 0.16 * sin(float(i) * 1.7);
        vec3 warm = (i & 1) == 0 ? vec3(1.00, 0.66, 0.34) : vec3(0.86, 0.90, 0.84);
        c += warm * (0.95 * SoftBox(r, vec3(sin(a), h, cos(a)), vec3(0.0, 1.0, 0.0), vec2(0.11, 0.17), soft + 0.16));
    }
    return c;
}

void main() {
    View v = frame.views[draw.ids.x];
    g_mip_bias = v.jitter.z;
    Material m = materials[draw.ids.y];
    uint flags = draw.ids.z & 0xFFu;
    float e = v.exposure.x;
    if (m.kind == KIND_CONSTANT || m.kind == KIND_SKY) {
        vec4 t = Tex(m.albedo, in_uv0);
        if ((m.flags & MAT_GLOW_COURSE) != 0u) {
            float strength = 0.0;
            float turn = GlowCourse(int(m.params.z), t.y, m.params.x, strength);
            vec3 glow = mix(m.albedo_factor.rgb, m.extra.rgb, turn) * (t.x * strength * m.params.y * e);
            vec4 nt = Tex(m.normal, in_uv0);
            vec2 nxy = vec2(nt.w, nt.y) * 2.0 - 1.0;
            vec3 n = normalize(normalize(in_tangent) * nxy.x + normalize(in_bitangent) * nxy.y + normalize(in_normal) * sqrt(Saturate(1.0 - dot(nxy, nxy)) + 1.0e-4));
            vec3 I = normalize(in_world - v.eye.xyz);
            vec3 Nw = normalize(mat3(v.inv_view) * n);
            float nv = Saturate(-dot(I, Nw));
            vec4 srm = Tex(m.specular, in_uv0);
            vec3 dx = dFdx(n), dy = dFdy(n);
            float roughness = min(1.0, sqrt(srm.g * srm.g + min(2.0 * (dot(dx, dx) + dot(dy, dy)), 0.2)));
            float index = m.indices.x;
            if (((m.flags >> 12u) & 3u) != 0u) {
                float mk = texelFetch(PT_TEX2D(m.aux0), ivec2(fract(in_uv0) * vec2(textureSize(PT_TEX2D(m.aux0), 0))), 0).x;
                index = mk >= 0.75 ? m.indices.w : mk >= 0.5 ? m.indices.z : mk >= 0.25 ? m.indices.y : m.indices.x;
            }
            vec3 tone = Img(RES_MATERIAL, SMP_POINT_CLAMP, vec2(index, 0.25)).rgb;
            vec3 f0 = tone * Saturate(srm.b * 1.7);
            float rim = pow(1.0 - nv, 5.0) * (1.0 - roughness) * (1.0 - roughness);
            vec3 mirrored = WeaponSurroundings(reflect(I, Nw), roughness, m.extra.w > 0.5) * (f0 + (1.0 - f0) * rim) * (m.albedo_factor.w * e);
            float peak = max(mirrored.r, max(mirrored.g, mirrored.b));
            mirrored *= 1.0 / (1.0 + 0.9 * max(peak - 0.35, 0.0));
            if (m.params.w > 0.0) {
                vec3 up = normalize(vec3(0.0, 1.0, 0.0) - I * 0.75);
                float key = Saturate(dot(Nw, up) * 0.72 + 0.28);
                vec3 falls = m.extra.w > 0.5 ? vec3(0.15, 0.155, 0.165) + vec3(0.97, 0.98, 1.00) * (key * key)
                                             : mix(vec3(0.16, 0.12, 0.08), vec3(0.17, 0.19, 0.22), 0.5 + 0.5 * Nw.y) + vec3(1.00, 0.93, 0.82) * (key * key);
                mirrored += Tex(m.aux1, in_uv0).rgb * falls * (m.params.w * e);
            }
            vec3 lit = min(glow + mirrored, vec3(32.0));
            float brightest = SrgbEncode(min(vec3(max(lit.r, max(lit.g, lit.b))), vec3(1.0))).x;
            float cover = max(0.6 * Saturate(brightest * 3.0), Saturate(t.x * t.x * 0.8)) * draw.tint.a;
            vec3 encoded = SrgbEncode(lit) * draw.tint.a;
            out_color = ForwardOut(HdrOutput() ? encoded : min(encoded, vec3(1.0)), cover);
            return;
        }
        float hdr_gain = HdrOutput() && m.params.w > 1.0 ? m.params.w : 1.0;
        vec3 c = min(vec3(32.0), m.albedo_factor.rgb * t.rgb * m.params.y * hdr_gain * e);
        float a = Saturate(m.albedo_factor.a * t.a * draw.tint.a);
        out_color = GammaSource(c, a);
        return;
    }
    vec3 N = normalize(in_normal);
    vec3 T = normalize(in_tangent);
    vec3 B = normalize(in_bitangent);
    if (m.kind == KIND_PARALLAX) {
        vec4 dirt = m.params.w > 0.5 ? Tex(m.aux2, clamp(in_uv0, 0.0, 1.0)) : vec4(0.0);
        if ((flags & 2u) != 0u) {
            dirt.a = (flags & 4u) != 0u ? 1.0 : 0.0;
        }
        vec3 Nw = normalize(mat3(v.inv_view) * N);
        vec3 irradiance = draw.aux0.rgb * Nw.y + draw.aux1.rgb;
        uint cones = floatBitsToUint(draw.aux0.w);
        for (uint i = 0u; i < 3u; ++i) {
            uint index = (draw.ids.z >> (8u + 8u * i)) & 0xFFu;
            if (index == 0xFFu) {
                continue;
            }
            Light l = frame.lights[index];
            vec3 lv = l.position.xyz - in_world;
            float dist = length(lv);
            float d = l.range.x + max(l.range.y, dist);
            float d2 = d * d;
            vec3 c = l.color.rgb * (float((cones >> (10u * i)) & 1023u) / 1023.0) * max(0.0, 1.0 / d2 - l.range.z * d2);
            irradiance += c * Saturate(dot(lv / max(dist, 1.0e-6), Nw));
        }
        vec3 lit = irradiance * e * ((flags & 16u) != 0u ? dirt.rgb : SrgbDecode(dirt.rgb));
        vec3 reflection = vec3(0.0);
        if ((flags & 1u) != 0u) {
            View capture = frame.views[uint(frame.mirror.x)];
            vec4 clip = capture.view_projection * vec4(in_world, 1.0);
            clip.xy -= capture.jitter.xy * clip.w;
            float size = frame.mirror.y;
            vec2 pixel = clamp((clip.xy / clip.w * 0.5 + 0.5) * size, vec2(0.5), vec2(size - 0.5));
            vec3 mirrored = Img(IMG_MIRROR, SMP_LINEAR_CLAMP, pixel * v.viewport.zw).rgb;
            mirrored = HdrOutput() ? clamp(mirrored, vec3(0.0), vec3(6.0e4)) : min(mirrored, vec3(1.0));
            reflection = SrgbEncode(mirrored);
            if ((flags & 8u) != 0u) {
                reflection = mirrored;
            }
        }
        float dither = ImgFetch(RES_DITHER, ivec2(gl_FragCoord.xy) & 7).z * 0.0078125;
        vec3 color = mix(reflection, lit, dirt.a) * (1.0 + dither) + dither;
        out_color = ForwardOut(HdrOutput() ? max(color, vec3(0.0)) : min(color, vec3(1.0)), 1.0);
        return;
    }
    vec3 n = N;
    if ((m.flags & MAT_NORMAL_MAP) != 0u) {
        vec4 nt = Tex(m.normal, in_uv0);
        vec2 nxy = vec2(nt.w, nt.y) * 2.0 - 1.0;
        float nz = sqrt(Saturate(1.0 - dot(nxy, nxy)) + 1.0e-4);
        n = normalize(T * nxy.x + B * nxy.y + N * nz);
    }
    vec3 Nw = normalize(mat3(v.inv_view) * n);
    vec3 I = normalize(in_world - v.eye.xyz);
    vec3 Rw = I - 2.0 * dot(Nw, I) * Nw;
    vec3 h = Rw - I;
    float nv = Saturate(dot(h * inversesqrt(max(dot(h, h), 1.0e-12)), Rw));
    float schlick = exp2(nv * (-5.5546875 * nv - 6.984375));
    float f0 = Img(RES_MATERIAL, SMP_POINT_CLAMP, vec2(m.indices.x, 0.75)).x;
    float F = Saturate(f0 + schlick - f0 * schlick);
    float power = exp2(12.0 - 11.0 * m.params.y);
    vec3 irradiance = draw.aux0.rgb * Nw.y + draw.aux1.rgb;
    vec3 highlight = vec3(0.0);
    uint cones = floatBitsToUint(draw.aux0.w);
    for (uint i = 0u; i < 3u; ++i) {
        uint index = (draw.ids.z >> (8u + 8u * i)) & 0xFFu;
        if (index == 0xFFu) {
            continue;
        }
        Light l = frame.lights[index];
        vec3 lv = l.position.xyz - in_world;
        float dist = length(lv);
        vec3 L = lv / max(dist, 1.0e-6);
        float d = l.range.x + max(l.range.y, dist);
        float d2 = d * d;
        vec3 c = l.color.rgb * (float((cones >> (10u * i)) & 1023u) / 1023.0) * max(0.0, 1.0 / d2 - l.range.z * d2);
        float ndl = Saturate(dot(L, Nw));
        float spec = ndl > 0.0 ? exp2(power * log2(max(0.0, Saturate(dot(normalize(L - I), Nw))))) : 0.0;
        irradiance += c * ndl;
        highlight += c * spec * ndl;
    }
    uint cube = (m.flags & MAT_COMMON_REFLECTION) != 0u ? uint(draw.aux1.w) : m.aux0;
    vec3 refl = texture(PT_TEXCUBE(cube), Rw).rgb;
    vec3 tint = (1.0 - F) * (m.albedo_factor.rgb - m.extra.rgb * refl);
    vec3 color = (m.albedo_factor.w * tint + m.extra.rgb * refl) * irradiance + highlight;
    float dither = ImgFetch(RES_DITHER, ivec2(gl_FragCoord.xy) & 7).z * 0.0078125;
    color = color * (e * (1.0 + dither)) + dither;
    float a = F * Tex(m.albedo, in_uv0).x * draw.tint.a;
    out_color = GammaSource(color, a);
}
