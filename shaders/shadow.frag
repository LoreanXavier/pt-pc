#version 460
#include "common.glsl"

layout(location = 0) in vec2 in_uv0;
layout(location = 1) in float in_hemisphere;

layout(push_constant) uniform DrawPush {
    mat4 model;
    uvec4 ids;
    vec4 tint;
} draw;

void main() {
    if (in_hemisphere < 0.0) {
        discard;
    }
    Material m = materials[draw.ids.y];
    if ((m.flags & MAT_ALPHA_TEST) != 0u) {
        float a = ConceptAlphaValue(m, texture(PT_TEX2D(m.albedo), in_uv0).a);
        float cut = ShadowAlphaCutoff(m.flags);
        if ((m.flags & MAT_CONCEPT_PROP) != 0u) {
            uint cp = uint(m.params.w + 0.5);
            if (cp == 2u) {
                cut = m.extra.w > 0.01 ? m.extra.w : 0.94;
            } else if (cp == 4u && m.extra.w > 0.01) {
                cut = m.extra.w;
            }
        }
        if (a < cut) {
            discard;
        }
    }
}
