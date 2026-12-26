#version 460
#include "common.glsl"

layout(push_constant) uniform PassPush {
    uvec4 ids;
    vec4 f0;
    vec4 f1;
    vec4 f2;
    mat4 m;
} pass;

layout(location = 0) in vec2 in_uv;
layout(location = 0) out vec4 out_color;

const vec3 luma = vec3(0.299, 0.587, 0.114);

vec3 TapeNoise(ivec2 cell, uint tick) {
    uint h = uint(cell.x) * 1664525u + uint(cell.y) * 1013904223u + tick * 2654435761u;
    h ^= h >> 16;
    h *= 2246822519u;
    h ^= h >> 13;
    h *= 3266489917u;
    h ^= h >> 16;
    return vec3(uvec3(h, h >> 10, h >> 20) & 1023u) / 511.5 - 1.0;
}

vec3 Grain(vec2 p, uint tick) {
    ivec2 i = ivec2(floor(p));
    vec2 f = fract(p);
    return mix(mix(TapeNoise(i, tick), TapeNoise(i + ivec2(1, 0), tick), f.x),
               mix(TapeNoise(i + ivec2(0, 1), tick), TapeNoise(i + ivec2(1), tick), f.x), f.y);
}

vec3 Playback(vec2 uv, vec2 stepUV) {
    vec2 dx = vec2(stepUV.x, 0.0);
    vec2 dy = vec2(0.0, stepUV.y);
    vec3 mid = ImgLod(pass.ids.x, SMP_LINEAR_CLAMP, uv, 0.0).rgb;
    vec3 a = ImgLod(pass.ids.x, SMP_LINEAR_CLAMP, uv - 0.78 * dx, 0.0).rgb;
    vec3 b = ImgLod(pass.ids.x, SMP_LINEAR_CLAMP, uv + 0.78 * dx, 0.0).rgb;
    vec3 c = ImgLod(pass.ids.x, SMP_LINEAR_CLAMP, uv - 1.65 * dx, 0.0).rgb;
    vec3 d = ImgLod(pass.ids.x, SMP_LINEAR_CLAMP, uv + 1.65 * dx, 0.0).rgb;
    vec3 e = ImgLod(pass.ids.x, SMP_LINEAR_CLAMP, uv - 3.2 * dx, 0.0).rgb;
    vec3 f = ImgLod(pass.ids.x, SMP_LINEAR_CLAMP, uv + 3.2 * dx, 0.0).rgb;
    vec3 echo = ImgLod(pass.ids.x, SMP_LINEAR_CLAMP, uv - 5.6 * dx, 0.0).rgb;
    vec3 up = ImgLod(pass.ids.x, SMP_LINEAR_CLAMP, uv - 0.55 * dy, 0.0).rgb;
    vec3 down = ImgLod(pass.ids.x, SMP_LINEAR_CLAMP, uv + 0.55 * dy, 0.0).rgb;
    vec3 center = 0.50 * mid + 0.25 * (up + down);
    float y = dot(0.42 * center + 0.22 * (a + b) + 0.07 * (c + d), luma);
    y += clamp(0.10 * (y - dot(0.5 * (e + f), luma)), -0.025, 0.025);
    y = mix(y, dot(echo, luma), 0.035);
    vec3 colour = 0.16 * center + 0.17 * a + 0.14 * b + 0.17 * c + 0.10 * d
                + 0.14 * e + 0.05 * f + 0.07 * echo;
    float fringe = clamp(dot(down - up, luma), -0.25, 0.25);
    return max(y, 0.0) + (colour - dot(colour, luma)) + vec3(0.20, -0.07, -0.15) * fringe;
}

vec3 TapeGrade(vec3 picture) {
    float y = max(0.0, dot(picture, luma));
    vec3 chroma = picture - y;
    float peak = max(chroma.r, max(chroma.g, chroma.b));
    vec2 pos = 2.0 * in_uv - 1.0;
    float edge = smoothstep(0.03, 1.4, dot(pos, pos * vec2(1.4, 0.65)));
    float gain = smoothstep(-4.9, -2.4, frame.views[pass.ids.w].exposure.z);
    float mid = smoothstep(0.035, 0.30, y) * (1.0 - smoothstep(0.065, 0.30, peak));
    float lift = (0.18 + 0.44 * gain) * (1.0 - 0.66 * edge) * mid * max(1.0 - y, 0.0);
    float shadow = smoothstep(0.0, 0.05, y) * (1.0 - smoothstep(0.04, 0.21, y));
    mid *= (0.55 + 0.45 * gain) * (1.0 - smoothstep(0.35, 0.76, y));
    float warm = smoothstep(0.014, 0.056, chroma.r - chroma.b);
    vec3 tint = vec3(-0.020, 0.011, 0.037) * shadow * (1.0 - warm)
              + vec3(0.045, 0.028, -0.086) * warm * mid;
    return y * (1.0 - 0.12 * shadow) + lift + chroma * (1.12 + 0.75 * mid) + tint;
}

vec3 Tracking(vec3 picture, vec2 p, vec3 row, uint tick) {
    float y = dot(picture, luma);
    vec3 error = Grain(vec2(13.0, p.y * 0.56), tick);
    float phase = smoothstep(462.0, 465.0, p.y);
    float strength = min(0.62, 0.025 + 0.30 * y + 1.18 * abs(picture.r - picture.b));
    vec3 tint = vec3(0.22 * error.x, -0.11 * error.x - 0.09 * error.z, 0.46 * error.z);
    picture = mix(picture, vec3(y) + tint * strength, phase);
    float broken = smoothstep(473.8, 479.5, p.y + 0.85 * row.x);
    vec3 noise = Grain(p * vec2(0.44, 1.40), tick);
    float snow = smoothstep(0.14, 0.79, noise.x + 0.29 * row.y);
    float streak = smoothstep(0.89, 0.99, row.z) * smoothstep(-0.45, 0.55, noise.z);
    return mix(picture, vec3(y * (0.78 + 0.36 * noise.y) + 0.86 * snow), broken) + 0.46 * streak;
}

void main() {
    uint tick = pass.ids.y;
    vec2 size = ImgSize(pass.ids.x);
    vec2 stepUV = vec2(size.y / size.x, 1.0) / 480.0;
    vec2 p = in_uv / stepUV;
    vec3 row = TapeNoise(ivec2(73, floor(p.y)), tick);
    vec3 drift = Grain(vec2(float(tick % 4096u) * 0.13, p.y * 0.028), 17u);
    float tear = smoothstep(463.0, 480.0, p.y);
    vec2 uv = in_uv + stepUV * vec2(0.31 * drift.x + row.x * (0.095 + 5.5 * tear), 0.075 * drift.y);
    vec3 picture = Playback(uv, stepUV);
    if (pass.ids.z == 0u) picture = TapeGrade(picture);
    float y = max(0.0, dot(picture, luma));
    float signal = smoothstep(0.0, 0.048, y);

    vec3 line = Grain(vec2(7.0, p.y * 0.78), tick / 3u);
    float loss = smoothstep(0.74, 0.98, abs(line.y));
    vec3 bleed = vec3(-0.002, 0.001, 0.010 + 0.038 * min(y, 0.6));
    picture += loss * signal * (bleed + clamp(0.20 * (y - picture), -0.035, 0.035));

    vec3 grain = Grain(p * vec2(0.59, 0.72), tick);
    vec3 mottle = Grain(p * vec2(0.23, 0.37), tick / 2u);
    float amount = 0.019 + 0.012 * smoothstep(0.03, 0.30, y) - 0.018 * smoothstep(0.50, 1.0, y);
    picture += signal * (amount * grain.x + 0.008 * mottle.y + 0.002 * row.y
               + (0.010 * grain.yzx + 0.020 * mottle) * (0.45 + min(y, 0.6)));
    if (p.y > 462.0) picture = Tracking(picture, p, row, tick);
    out_color = vec4(max(picture, 0.0), 1.0);
}
