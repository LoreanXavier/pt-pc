#version 460
#include "common.glsl"
#include "concept_air.glsl"

layout(push_constant) uniform PassPush {
    uvec4 ids;
    vec4 f0;
    vec4 f1;
    vec4 f2;
    mat4 m;
} pass;

layout(location = 0) in vec2 in_uv;
layout(location = 0) out vec4 out_color;

void main() {
    ivec2 pixel = ConceptAirPixel(ivec2(gl_FragCoord.xy), ivec2(ImgSize(IMG_DEPTH)));
    float depth = ImgFetch(IMG_DEPTH, pixel).x;
    out_color = ConceptAir(frame.views[pass.ids.x], vec2(pixel) + 0.5, depth, gl_FragCoord.xy);
}
