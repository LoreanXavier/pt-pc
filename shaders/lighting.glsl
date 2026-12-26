#ifdef PT_SHADOW_GATHER
/* macOS (docs/macos.md): a comparison sampler on images[] makes SPIRV-Cross declare the whole array depth2d, and Metal then reads the
   G-buffer through it as one channel (normal (r, r, r)); the sampler's bilinear 2x2 LESS comparison from a gather instead */
float ShadowTap(vec2 uv, float zref) {
    vec4 d = textureGather(sampler2D(images[IMG_SHADOW], samplers[SMP_POINT_CLAMP]), uv, 0);
    vec2 f = fract(uv * ImgSize(IMG_SHADOW) - 0.5);
    vec4 lit = vec4(lessThan(vec4(zref), d));
    return mix(mix(lit.w, lit.z, f.x), mix(lit.x, lit.y, f.x), f.y);
}
#else
#ifdef PT_D3D12
/* D3D12: the comparison sampler is not one of samplers[] (common.glsl); the host binds a SamplerComparisonState here (LESS, linear) */
layout(set = 1, binding = 6) uniform samplerShadow shadow_sampler;
#define PT_SHADOW_SAMPLER shadow_sampler
#else
#define PT_SHADOW_SAMPLER samplers[SMP_SHADOW]
#endif
float ShadowTap(vec2 uv, float zref) {
    return texture(sampler2DShadow(images[IMG_SHADOW], PT_SHADOW_SAMPLER), vec3(uv, zref));
}
#endif

vec2 Dither2x2(vec3 frag) {
    return vec2(fract(0.5 * (frag.x - 0.5)) >= 0.3 ? 1.0 : -1.0, fract(0.5 * (frag.y - 0.5)) >= 0.3 ? 1.0 : -1.0);
}

float ShadowPcf(vec2 uv, float zref, vec2 lo, vec2 hi, vec2 texel, vec3 frag, float rotate, float frame_time, vec4 temporal) {
    vec2 d = temporal.w > 0.5 && rotate <= 0.5 ? temporal.yz : Dither2x2(frag);
    mat2 rot = mat2(1.0);
    if (rotate > 0.5) {
        float ign = fract(52.9829189 * fract(0.06711056 * frag.x + 0.00583715 * frag.y));
        float temporal_step = fract(frame_time * 60.0 * 0.6180339887);
        float angle = (ign + temporal_step) * 6.28318530718;
        float cos_a = cos(angle);
        float sin_a = sin(angle);
        rot = mat2(cos_a, -sin_a, sin_a, cos_a);
    }
    vec2 t0 = rot * vec2( 0.5, -0.5) + 0.125 * d;
    vec2 t1 = rot * vec2(-0.5, -0.5) + 0.125 * d;
    vec2 t2 = rot * vec2(-0.5,  0.5) + 0.125 * d;
    vec2 t3 = rot * vec2( 0.5,  0.5) + 0.125 * d;
    float sum = 0.0;
    sum += ShadowTap(clamp(uv + t0 * texel, lo, hi), zref);
    sum += ShadowTap(clamp(uv + t1 * texel, lo, hi), zref);
    sum += ShadowTap(clamp(uv + t2 * texel, lo, hi), zref);
    sum += ShadowTap(clamp(uv + t3 * texel, lo, hi), zref);
    return sum;
}

float ConceptSoftShadowPcf(vec2 uv, float zref, vec2 lo, vec2 hi, vec2 texel, vec3 frag, float source_radius) {
    float ign = fract(52.9829189 * fract(0.06711056 * frag.x + 0.00583715 * frag.y));
    float angle = ign * 6.28318530718;
    float spread = mix(1.4, 4.4, clamp(source_radius * 3.5, 0.0, 1.0));
    float sum = 0.0;
    for (int i = 0; i < 8; ++i) {
        float r = sqrt((float(i) + 0.5) / 8.0) * spread;
        float theta = angle + float(i) * 2.39996323;
        vec2 off = vec2(cos(theta), sin(theta)) * r * texel;
        sum += ShadowTap(clamp(uv + off, lo, hi), zref);
    }
    return sum * 0.5;
}

float SpotShadow(Light l, View v, vec3 world, float shadow_cone, vec3 frag) {
    vec3 receiver = world + v.inv_view[2].xyz * l.range.w + normalize(l.direction.xyz) * l.direction.w;
    vec4 c = l.shadow * vec4(receiver, 1.0);
    if (c.w <= 0.0) {
        return 1.0;
    }
    vec3 ndc = c.xyz / c.w;
    vec2 local = ndc.xy * 0.5 + 0.5;
    if (any(lessThan(local, vec2(0.0))) || any(greaterThan(local, vec2(1.0)))) {
        return 1.0;
    }
    vec2 texel = 1.0 / ImgSize(IMG_SHADOW);
    vec2 lo = l.shadow_rect.xy + texel;
    vec2 hi = l.shadow_rect.xy + l.shadow_rect.zw - texel;
    vec2 uv = l.shadow_rect.xy + local * l.shadow_rect.zw;
    float pcf = frame.display.w > 0.5
        ? ConceptSoftShadowPcf(uv, ndc.z, lo, hi, texel, frag, l.color.w)
        : ShadowPcf(uv, ndc.z, lo, hi, texel, frag, v.jitter.w, v.exposure.w, v.temporal);
    float s = 1.0 - 0.25 * shadow_cone * pcf;
    return s * s;
}

float PointShadow(Light l, View v, vec3 view_pos, vec3 frag) {
    vec3 biased = vec3(view_pos.xy, view_pos.z + l.direction.w * l.cone.w);
    vec3 world = (v.inv_view * vec4(biased, 1.0)).xyz;
    vec3 d = (l.shadow * vec4(world, 1.0)).xyz;
    float len = max(length(d), 1.0e-5);
    float s = d.z <= 0.0 ? -1.0 : 1.0;
    vec2 p = vec2(-d.x, d.y) / (len + abs(d.z));
    vec2 local = vec2(0.5 * ((p.x * 0.99902344 + s) * 0.5) + 0.5, 0.5 - 0.5 * p.y * 0.99902344);
    float zref = 1.0 - len * l.cone.z;
    vec2 texel = 1.0 / ImgSize(IMG_SHADOW);
    vec2 uv = l.shadow_rect.xy + local * l.shadow_rect.zw - 0.5 * texel;
    vec2 lo = l.shadow_rect.xy + 0.5 * texel;
    vec2 hi = l.shadow_rect.xy + l.shadow_rect.zw - 0.5 * texel;
    float pcf = frame.display.w > 0.5
        ? ConceptSoftShadowPcf(uv, zref, lo, hi, texel, frag, l.color.w)
        : ShadowPcf(uv, zref, lo, hi, texel, frag, v.jitter.w, v.exposure.w, v.temporal);
    float sh = 1.0 - 0.25 * pcf;
    return sh * sh;
}

struct Surface {
    vec3 P;
    vec3 world;
    vec3 N;
    float aux_w;
    float roughness;
    float specular;
    float material_u;
    float translucency;
};

#ifdef PT_RT_FULL
vec3 g_full_n = vec3(0.0);
float g_full_shadow_cone = 1.0;
bool g_full_lit = false;
#endif
#if defined(PT_RT_SHADOWS) || defined(PT_RT_CONTACT)
float g_contact_reach = 0.0;
bool g_contact_legacy = false;
uint g_contact_samples = 0u;
#endif

bool EvaluateLight(Light l, View v, Surface s, bool shadows, vec2 frag, out vec3 diffuse, out vec3 specular) {
    const vec3 dither_frag = vec3(frag, v.exposure.w);
    diffuse = vec3(0.0);
    specular = vec3(0.0);
    if (l.info.z == 1) {
        vec3 q = (l.area * vec4(s.world, 1.0)).xyz;
        float inside = 1.0 - max(abs(q.z), max(abs(q.x), abs(q.y)));
        if (inside < 0.0) {
            return false;
        }
    } else if (l.info.z == 2) {
        vec4 q = l.area * vec4(s.world, 1.0);
        if (q.w <= 0.0) {
            return false;
        }
        vec3 aperture = q.xyz / q.w;
        if (0.5 - max(abs(aperture.z), max(abs(aperture.x), abs(aperture.y))) < 0.0) {
            return false;
        }
    }
    bool spot = l.position.w > 0.5;
    vec3 light_pos = (v.view * vec4(l.position.xyz, 1.0)).xyz;
    vec3 lv = light_pos - s.P;
    float dist = length(lv);
    vec3 L = lv / max(dist, 1.0e-6);
    float d = spot ? max(l.range.y, dist + l.range.x) : max(l.range.y, dist) + l.range.x;
    float d2 = d * d;
    float att = max(0.0, 1.0 / d2 - d2 * l.range.z);
    vec3 radiance = l.color.rgb * att * v.exposure.x;
    float shadow_cone = 1.0;
    if (spot) {
        vec3 axis = mat3(v.view) * l.direction.xyz;
        float cos_a = dot(axis, -L);
        float cone = pow(abs(Saturate((cos_a - l.cone.x) * l.cone.y)), l.cone.z);
        radiance *= cone;
        float sc = Saturate((cos_a - l.shadow_cone.x) * l.shadow_cone.y);
        shadow_cone = sc * sc;
    }
    if (length(radiance) <= 1.0e-4) {
        return false;
    }
#ifdef PT_LIGHT_GBUFFER_LATE
    {
        ivec2 pixel = ivec2(frag);
        vec4 g_normal = ImgFetch(IMG_NORMAL, pixel);
        vec4 g_material = ImgFetch(IMG_MATERIAL, pixel);
        s.N = DecodeNormal(g_normal.xyz);
        s.aux_w = g_normal.w;
        s.roughness = g_material.x;
        s.specular = g_material.y;
        s.material_u = g_material.z;
        s.translucency = g_material.w;
    }
#endif
    float shadow = 1.0;
#ifdef PT_RT_FULL
    g_full_n = s.translucency > 0.0 ? vec3(0.0) : normalize(mat3(v.inv_view) * s.N);
    g_full_shadow_cone = shadow_cone;
    g_full_lit = dot(s.N, L) > 0.0 || s.translucency > 0.0;
#else
    if (l.info.x >= 0 && shadows) {
#ifdef PT_RT_SHADOWS
        if (dot(s.N, L) > 0.0 || s.translucency > 0.0) {
            vec3 n = s.translucency > 0.0 ? vec3(0.0) : normalize(mat3(v.inv_view) * s.N);
            shadow = RtShadow(l, s.world, n, spot, shadow_cone, frag, v.exposure.w);
        }
#else
        shadow = spot ? SpotShadow(l, v, s.world, shadow_cone, dither_frag) : PointShadow(l, v, s.P, dither_frag);
#endif
    }
#endif
    float vis = 1.0 + l.scales.z * (shadow - 1.0);
#if defined(PT_RT_SHADOWS) || defined(PT_RT_CONTACT)
    if (g_contact_reach > 0.0 && (uint(l.scales.w) & 1u) != 0u && (g_contact_legacy || l.scales.z > 0.0) && (dot(s.N, L) > 0.0 || s.translucency > 0.0)) {
        vec3 n_world = normalize(mat3(v.inv_view) * s.N);
        if (g_contact_samples > 0u && !g_contact_legacy) {
            float contact = RtContactSoft(l, s.world, n_world, s.translucency > 0.0, g_contact_reach, shadow_cone, g_contact_samples, frag,
                                          v.exposure.w);
            if (contact < 1.0) {
                vis = 1.0 + l.scales.z * (min(shadow, contact * contact) - 1.0);
            }
        } else {
            float t = RtContactDistance(l, s.world, n_world, g_contact_reach);
            if (t >= 0.0) {
                if (g_contact_legacy) {
                    vis *= 1.0 - Saturate(2.0 * (1.0 - t / g_contact_reach));
                } else {
                    float contact = 1.0 - shadow_cone * (1.0 - smoothstep(0.0, g_contact_reach, t));
                    vis = 1.0 + l.scales.z * (min(shadow, contact * contact) - 1.0);
                }
            }
        }
    }
#endif
    vec3 mask = vec3(1.0);
    if (l.info.y >= 0 || l.info.w > 0) {
        vec4 c = l.mask * vec4(s.world, 1.0);
        if (c.w > 0.0) {
            vec2 uv = vec2(0.5 * c.x / c.w + 0.5, 1.0 - (0.5 * c.y / c.w + 0.5));
            if (l.info.w > 0) {
                mask = textureLod(PT_TEX2D(uint(l.info.w - 1)), LightMaskUv(uint(l.scales.w), uv), LightMaskLod(uint(l.scales.w))).rgb;
            } else {
                mask = ImgLod(uint(l.info.y), SMP_LINEAR_WRAP, LightMaskUv(uint(l.scales.w), uv), LightMaskLod(uint(l.scales.w))).rgb;
            }
        } else {
            mask = vec3(0.0);
        }
    }
    vec3 N = s.N;
    vec3 V = -normalize(s.P);
    vec3 R = reflect(-V, N);
    vec3 to_ray = R - L;
    float k = Saturate(Saturate(0.9 * l.color.w / d) / max(length(to_ray), 1.0e-6));
    vec3 Ls = normalize(L + to_ray * k);
    vec3 H = normalize(Ls + V);
    float NdotH = Saturate(dot(N, H));
    float NdotL = dot(N, L);
    float LdotH = dot(H, L);
    if (s.aux_w < -0.5) {
        float NdotV = max(dot(N, V), 1.0e-4);
        float VdotH = Saturate(dot(H, V));
        if (s.aux_w > -1.75) {
            float sss = Saturate((-1.0 - s.aux_w) * 2.0);
            float wrap = s.translucency;
            float diff_wrap = Saturate((NdotL + wrap) / (1.0 + wrap));
            float term_band = Saturate(1.0 - abs(NdotL - 0.05) / (0.65 + 0.5 * wrap));
            float sss_lobe = term_band * term_band * sss;
            vec3 diff_rgb = vec3(diff_wrap) + sss_lobe * vec3(0.28, 0.09, 0.03);
            float r = clamp(s.roughness, 0.28, 0.95);
            float a = r * r;
            float a2 = a * a;
            float denom = NdotH * NdotH * (a2 - 1.0) + 1.0;
            float D_ggx = a2 / max(3.14159265 * denom * denom, 1.0e-5);
            float F_skin = 0.028 + 0.972 * pow(1.0 - VdotH, 5.0);
            float k_g = (r + 1.0);
            k_g = (k_g * k_g) * 0.125;
            float pos_nl = max(NdotL, 0.0);
            float G_v = NdotV / (NdotV * (1.0 - k_g) + k_g);
            float G_l = pos_nl / (pos_nl * (1.0 - k_g) + k_g);
            float spec_skin = pos_nl * D_ggx * F_skin * G_v * G_l / max(4.0 * NdotV * max(pos_nl, 1.0e-4), 1.0e-4);
            spec_skin *= 3.14159265;
            spec_skin = spec_skin / (1.0 + 0.35 * spec_skin);
            diffuse = radiance * l.scales.y * diff_rgb * vis * mask;
            specular = radiance * l.scales.x * s.specular * spec_skin * vis * mask;
        } else if (s.aux_w > -9.0) {
            float phi = (-2.0 - s.aux_w) - 3.14159265;
            vec3 u_axis, v_axis;
            ConceptHairBasis(N, u_axis, v_axis);
            vec3 T = cos(phi) * u_axis + sin(phi) * v_axis;
            float noise_c = (s.translucency - 0.5) * 2.0;
            float shift_amp = s.material_u;
            vec3 T1 = normalize(T + (0.08 + shift_amp * noise_c) * N);
            vec3 T2 = normalize(T + (-0.12 + shift_amp * 1.4 * noise_c) * N);
            float k_h = Saturate(Saturate(0.9 * min(l.color.w, 0.14) / d) / max(length(to_ray), 1.0e-6));
            vec3 H_hair = normalize(normalize(L + to_ray * k_h) + V);
            float T1dotH = dot(T1, H_hair);
            float T2dotH = dot(T2, H_hair);
            float sinTH1 = sqrt(max(0.0, 1.0 - T1dotH * T1dotH));
            float sinTH2 = sqrt(max(0.0, 1.0 - T2dotH * T2dotH));
            float r_h = clamp(s.roughness, 0.25, 0.90);
            float exp1 = mix(84.0, 16.0, r_h);
            float exp2 = mix(24.0, 6.0, r_h);
            float dir_atten = smoothstep(-0.15, 0.45, NdotL);
            float k1 = pow(sinTH1, exp1);
            float k2 = pow(sinTH2, exp2);
            float diff_h = Saturate((NdotL + 0.22) / 1.22) * (0.88 + 0.20 * s.translucency) * 0.80;
            vec3 spec_h = (vec3(0.76, 0.80, 0.72) * (0.11 * k1) + vec3(0.62, 0.66, 0.56) * (0.055 * k2)) * dir_atten;
            diffuse = radiance * l.scales.y * diff_h * vis * mask;
            specular = radiance * l.scales.x * s.specular * spec_h * vis * mask;
        } else if (s.aux_w > -15.0) {
            float warm_e = step(1.5, -10.0 - s.aux_w);
            float wetness = Saturate(-10.0 - s.aux_w - 2.0 * warm_e);
            float wrap_e = s.translucency;
            float diff_e = Saturate((NdotL + wrap_e) / (1.0 + wrap_e));
            float k_e = Saturate(Saturate(0.9 * min(l.color.w, 0.05) / d) / max(length(to_ray), 1.0e-6));
            vec3 H_eye = normalize(normalize(L + to_ray * k_e) + V);
            float NdotH_e = Saturate(dot(N, H_eye));
            float VdotH_e = Saturate(dot(H_eye, V));
            float r_sharp = clamp(s.roughness, 0.04, 0.35);
            float a1 = r_sharp * r_sharp;
            float a1_2 = a1 * a1;
            float d1 = NdotH_e * NdotH_e * (a1_2 - 1.0) + 1.0;
            float D1 = a1_2 / max(3.14159265 * d1 * d1, 1.0e-6);
            float a2 = 0.24 * 0.24;
            float a2_2 = a2 * a2;
            float d2 = NdotH_e * NdotH_e * (a2_2 - 1.0) + 1.0;
            float D2 = a2_2 / max(3.14159265 * d2 * d2, 1.0e-5);
            float F_eye = 0.025 + 0.975 * pow(1.0 - VdotH_e, 5.0);
            float spec_eye = max(NdotL, 0.0) * F_eye * (D1 * 0.22 + D2 * 0.06) * 3.14159265 * (0.25 + 0.75 * wetness);
            spec_eye = min(spec_eye, 2.2);
            if (warm_e > 0.5) {
                float rl_e = dot(R, L);
                vec3 T_e = normalize(cross(L, vec3(0.0, 1.0, 0.0)) + vec3(1.0e-5, 0.0, 0.0));
                vec3 B_e = cross(T_e, L);
                vec2 q_e = vec2(dot(R, T_e), dot(R, B_e)) / max(rl_e, 1.0e-4);
                float cornea_e = 1.0 - smoothstep(0.18, 0.33, s.roughness);
                float span_e = clamp(l.color.w / max(d, 0.05), 0.0, 1.0);
                vec2 extent_e = vec2(0.109, 0.193) + vec2(0.078, 0.134) * span_e;
                vec2 lobe_e = q_e / (extent_e * mix(1.32, 1.0, cornea_e));
                float r2_e = dot(lobe_e, lobe_e);
                float glint_e = 0.87 * exp2(-1.65 * r2_e) + 0.13 * exp2(-0.36 * r2_e);
                glint_e *= max(rl_e, 0.0) * (0.25 + 0.75 * wetness) * mix(1.35, 3.60, cornea_e);
                spec_eye = max(spec_eye * mix(0.35, 0.08, cornea_e), glint_e);
            }
            float sheen_w = smoothstep(0.25, 0.38, s.roughness);
            float sheen_e = sheen_w * mix(1.2, 0.93, warm_e) * max(NdotL, 0.0) * pow(NdotH_e, 64.0) * (0.25 + 0.75 * wetness);
            diffuse = radiance * l.scales.y * diff_e * vis * mask;
            specular = radiance * l.scales.x * s.specular * (vec3(spec_eye) * mix(vec3(1.0), vec3(1.0, 0.90, 0.76), warm_e) + sheen_e * vec3(1.0, 0.90, 0.76)) * vis * mask;
        } else {
            float wetness = Saturate(-20.0 - s.aux_w);
            float wrap_w = s.translucency;
            float diff_w = Saturate((NdotL + wrap_w) / (1.0 + wrap_w));
            float pos_nl = max(NdotL, 0.0);
            float k_w = Saturate(Saturate(0.9 * min(l.color.w, 0.14) / d) / max(length(to_ray), 1.0e-6));
            vec3 H_wet = normalize(normalize(L + to_ray * k_w) + V);
            float NdotH_w = Saturate(dot(N, H_wet));
            float VdotH_w = Saturate(dot(H_wet, V));
            float r_coat = clamp(s.material_u, 0.035, 0.45);
            float a_c = r_coat * r_coat;
            float a_c2 = a_c * a_c;
            float d_c = NdotH_w * NdotH_w * (a_c2 - 1.0) + 1.0;
            float D_coat = a_c2 / max(3.14159265 * d_c * d_c, 1.0e-5);
            float r_base = clamp(s.roughness, 0.08, 0.95);
            float a_b = r_base * r_base;
            float a_b2 = a_b * a_b;
            float d_b = NdotH_w * NdotH_w * (a_b2 - 1.0) + 1.0;
            float D_base = a_b2 / max(3.14159265 * d_b * d_b, 1.0e-5);
            float F_wet = 0.048 + 0.952 * pow(1.0 - VdotH_w, 5.0);
            float spec_wet = pos_nl * F_wet * (D_coat * 0.52 * wetness + D_base * 0.24) * 3.14159265;
            float hi_wet = smoothstep(0.85, 0.98, wetness);
            float wet_cap = mix(0.10, 0.024, hi_wet);
            spec_wet = spec_wet / (1.0 + wet_cap * spec_wet);
            float wet_diff_scale = mix(1.0, 0.72, wetness);
            diffuse = radiance * l.scales.y * diff_w * wet_diff_scale * vis * mask;
            float wet_spec_mult = mix(2.35, 5.6, hi_wet);
            specular = radiance * l.scales.x * (s.specular * wet_spec_mult) * spec_wet * vis * mask;
        }
        return true;
    }
    vec4 mat0 = Img(RES_MATERIAL, SMP_POINT_CLAMP, vec2(s.material_u, 0.25));
    vec4 mat1 = Img(RES_MATERIAL, SMP_POINT_CLAMP, vec2(s.material_u, 0.75));
    vec3 lut_uv = vec3(NdotH * NdotH * 0.984375 + 0.0078125, s.roughness * s.roughness * 0.9375 + 0.03125, mat1.w * mat1.w * 0.9375 + 0.03125);
    vec2 ndf = texture(sampler3D(lut2_image, samplers[SMP_LINEAR_CLAMP]), lut_uv).xy;
    float D = ndf.x * ndf.x / max(ndf.y * ndf.y, 1.0e-8);
    float F = Img(RES_LUT1, SMP_LINEAR_CLAMP, vec2(LdotH, mat1.x)).x;
    float spec = Saturate(4.0 * NdotL) * F * D;
    float w = s.translucency;
    float diff = Saturate(max(NdotL + w * (1.0 - NdotL * NdotL), w * mat0.w));
    diffuse = radiance * l.scales.y * diff * vis * mask;
    specular = radiance * l.scales.x * s.specular * mat0.rgb * spec * vis * mask;
    return true;
}
