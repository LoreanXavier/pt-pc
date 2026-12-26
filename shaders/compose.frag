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

float BloomAlpha(vec3 color) {
    float r = Luma709(color) / 32.0;
    return r * inversesqrt(max(1.0 / 512.0, r));
}

void TppFog(vec3 eye, vec3 point, out vec3 inscatter, out float transmittance) {
    vec4 g0 = frame.fog[0];
    vec4 g1 = frame.fog[1];
    vec4 mie = frame.fog[2];
    vec4 ray = frame.fog[3];
    vec3 d = point - eye;
    vec3 dh = 0.01 * d;
    float dist = length(dh);
    float cos_theta = dot(frame.fog[7].xyz, dh / max(0.0001, dist));
    float height = max(1.0e-6, 100.0 * g0.y * dh.y);
    float amount = g0.x * pow(max(0.0, dist - g0.z * 0.01), g1.w);
    float depth = (amount * 100.0 - 100.0 * amount * exp(-height)) / height;
    float rayleigh_phase = 0.059683103 * cos_theta * cos_theta + 0.059683103;
    float m = 1.0 - cos_theta * mie.w;
    float mie_phase = 0.07957747 * (1.0 - mie.w * mie.w) / (m * m);
    vec3 sigma = mie.rgb + ray.rgb;
    vec3 directional = ray.w * (mie.rgb * mie_phase + ray.rgb * rayleigh_phase) / max(vec3(1.0e-6), sigma);
    float opacity = 1.0 - exp(-depth);
    vec3 color = g1.rgb + directional * (1.0 - exp(-depth * sigma));
    inscatter = clamp(color * opacity, 0.0, 1.0);
    transmittance = 1.0 - opacity;
}

vec3 ConceptVolumetricHaze(vec3 eye, vec3 ray_dir, float hit_dist, vec2 frag) {
    float scatter = frame.fog[4].x;
    if (scatter <= 1.0e-5) {
        return vec3(0.0);
    }
    float g = min(frame.fog[4].y, 0.36);
    float h_falloff = frame.fog[4].z;
    float max_dist = min(hit_dist, frame.fog[4].w);
    if (max_dist <= 0.12) {
        return vec3(0.0);
    }
    vec3 tint = frame.fog[5].rgb;
    uint light_count = min(uint(frame.fog[5].w + 0.5), 24u);
    if (light_count == 0u) {
        return vec3(0.0);
    }
    float base_y = frame.fog[6].x;
    float exp_scale = frame.fog[6].y;
    float frame_phase = frame.fog[6].z;
    float ign = fract(52.9829189 * fract(dot(frag + 5.588238 * frame_phase, vec2(0.06711056, 0.00583715))));
    const int kSteps = 12;
    float t_start = 0.10;
    float span = max_dist - t_start;
    if (span <= 0.02) {
        return vec3(0.0);
    }
    float dt = span / float(kSteps);
    float g2 = g * g;
    vec3 accum = vec3(0.0);
    for (int s = 0; s < kSteps; ++s) {
        float t = t_start + (float(s) + ign) * dt;
        vec3 p = eye + ray_dir * t;
        float h_dens = exp(-max(0.0, p.y - base_y) * h_falloff);
        float near_ramp = smoothstep(0.45, 3.40, t);
        float w_step = h_dens * near_ramp;
        if (w_step <= 1.0e-4) {
            continue;
        }
        vec3 step_light = vec3(0.0);
        for (uint i = 0u; i < light_count; ++i) {
            Light l = frame.lights[i];
            if (l.shadow_cone.w < 0.0) {
                continue;
            }
            vec3 lv = l.position.xyz - p;
            float dist2 = dot(lv, lv);
            float inv_r2 = sqrt(max(l.range.z, 1.0e-12));
            float r2 = dist2 * inv_r2;
            if (r2 >= 1.0) {
                continue;
            }
            float edge = 1.0 - r2;
            float smooth_win = edge * edge;
            float d = sqrt(dist2);
            float atten = smooth_win / (dist2 + 0.75);
            if (atten <= 1.0e-5) {
                continue;
            }
            vec3 L = lv / max(d, 1.0e-5);
            float cone = 1.0;
            if (l.position.w > 0.5) {
                float cos_a = dot(normalize(l.direction.xyz), -L);
                float c_lin = Saturate((cos_a - l.cone.x) * l.cone.y);
                float c_sm = c_lin * c_lin * (3.0 - 2.0 * c_lin);
                cone = pow(c_sm, max(l.cone.z, 1.25));
                if (cone <= 1.0e-4) {
                    continue;
                }
            }
            float cos_t = dot(ray_dir, L);
            float denom = max(1.0 + g2 - 2.0 * g * cos_t, 0.14);
            float hg = (1.0 - g2) / (12.5663706 * denom * sqrt(denom));
            float phase = mix(0.07957747, hg, 0.42);
            step_light += l.color.rgb * l.scales.y * atten * cone * phase;
        }
        accum += step_light * w_step * dt;
    }
    vec3 haze = accum * scatter * exp_scale * tint;
    return haze / (vec3(1.0) + haze * 1.4);
}

float VolHash31(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

float VolNoise3D(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float n000 = VolHash31(i + vec3(0.0, 0.0, 0.0));
    float n100 = VolHash31(i + vec3(1.0, 0.0, 0.0));
    float n010 = VolHash31(i + vec3(0.0, 1.0, 0.0));
    float n110 = VolHash31(i + vec3(1.0, 1.0, 0.0));
    float n001 = VolHash31(i + vec3(0.0, 0.0, 1.0));
    float n101 = VolHash31(i + vec3(1.0, 0.0, 1.0));
    float n011 = VolHash31(i + vec3(0.0, 1.0, 1.0));
    float n111 = VolHash31(i + vec3(1.0, 1.0, 1.0));
    float nx00 = mix(n000, n100, f.x);
    float nx10 = mix(n010, n110, f.x);
    float nx01 = mix(n001, n101, f.x);
    float nx11 = mix(n011, n111, f.x);
    return mix(mix(nx00, nx10, f.y), mix(nx01, nx11, f.y), f.z);
}

const mat3 kNoiseTurn = mat3(0.00, 0.80, 0.60, -0.80, 0.36, -0.48, -0.60, -0.48, 0.64);
float VolFbm3DStepped(vec3 p, float stride) {
    p = kNoiseTurn * p;
    vec3 q = kNoiseTurn * p;
    float a = 1.0 - smoothstep(0.55, 1.40, stride);
    float b = 1.0 - smoothstep(0.55, 1.40, stride * 2.07);
    float c = 1.0 - smoothstep(0.55, 1.40, stride * 4.21);
    float v = 0.56 * mix(0.5, VolNoise3D(p), max(a, 0.45));
    v += 0.29 * (b > 0.0 ? mix(0.5, VolNoise3D(q * 2.07 + vec3(13.7, -7.3, 5.1)), b) : 0.5);
    v += 0.15 * (c > 0.0 ? mix(0.5, VolNoise3D(kNoiseTurn * q * 4.21 + vec3(-4.9, 11.2, -9.4)), c) : 0.5);
    return v;
}

void ConceptVolumetricSmoke(vec3 eye, vec3 ray_dir, float hit_dist, vec2 frag,
                            out vec3 inscatter, out float trans) {
    inscatter = vec3(0.0);
    trans = 1.0;
    float density = frame.concept_vol[0].w;
    if (density <= 1.0e-5) {
        return;
    }
    vec3 center = frame.concept_vol[0].xyz;
    vec3 extents = frame.concept_vol[1].xyz;
    float h_falloff = frame.concept_vol[1].w;
    vec3 albedo = frame.concept_vol[2].rgb;
    float floor_y = frame.concept_vol[2].w;
    float ambient = frame.concept_vol[3].x;
    float light_gain = frame.concept_vol[3].y;
    float noise_scale = frame.concept_vol[3].z;
    float phase = frame.concept_vol[3].w;

    vec3 box_min = center - extents;
    vec3 box_max = center + extents;
    vec3 safe_d = vec3(
        abs(ray_dir.x) < 1.0e-5 ? 1.0e-5 : ray_dir.x,
        abs(ray_dir.y) < 1.0e-5 ? 1.0e-5 : ray_dir.y,
        abs(ray_dir.z) < 1.0e-5 ? 1.0e-5 : ray_dir.z
    );
    vec3 inv_d = 1.0 / safe_d;
    vec3 t0s = (box_min - eye) * inv_d;
    vec3 t1s = (box_max - eye) * inv_d;
    vec3 tmin_v = min(t0s, t1s);
    vec3 tmax_v = max(t0s, t1s);
    float t_enter = max(max(tmin_v.x, max(tmin_v.y, tmin_v.z)), 0.08);
    float t_exit = min(min(tmax_v.x, min(tmax_v.y, tmax_v.z)), hit_dist);
    if (t_exit <= t_enter + 0.01) {
        return;
    }

    uint light_count = min(uint(frame.fog[5].w + 0.5), 20u);
    float exp_scale = frame.fog[6].y;
    float frame_phase = frame.fog[6].z;
    float ign = fract(52.9829189 * fract(dot(frag + 5.588238 * frame_phase, vec2(0.06711056, 0.00583715))));

    const int kSteps = 20;
    float span = min(t_exit - t_enter, 18.0);
    float dt = span / float(kSteps);
    vec3 drift = vec3(phase * 0.22, -phase * 0.14, phase * 0.19);
    const float g = 0.36;
    const float g2 = g * g;
    float column = smoothstep(1.5, 2.75, extents.y) * smoothstep(0.60, 1.55, density);

    for (int s = 0; s < kSteps; ++s) {
        if (trans < 0.025) {
            break;
        }
        float t = t_enter + (float(s) + ign) * dt;
        vec3 p = eye + ray_dir * t;
        vec3 rel = abs(p - center) / extents;
        float edge_x = 1.0 - smoothstep(0.38, 1.0, rel.x);
        float edge_y = 1.0 - smoothstep(0.22, 1.0, rel.y);
        float edge_z = 1.0 - smoothstep(0.38, 1.0, rel.z);
        float edge_mask = edge_x * edge_y * edge_z;
        if (edge_mask <= 1.0e-4) {
            continue;
        }
        float dy = p.y - floor_y;
        float h_mask = exp(-max(0.0, dy) * h_falloff) * smoothstep(-0.22, 0.06, dy);
        if (h_mask <= 1.0e-4) {
            continue;
        }
        float near_fade = smoothstep(0.22, 1.10, t);
        vec3 np = p * noise_scale + drift;
        float fbm = VolFbm3DStepped(np, dt * noise_scale);
        float billow = smoothstep(0.28, 0.80, fbm);
        float sigma = density * edge_mask * h_mask * near_fade * (0.10 + 1.55 * billow);
        if (sigma <= 1.0e-4) {
            continue;
        }
        vec3 step_light = vec3(0.0);
        if (light_gain > 1.0e-4) {
            for (uint i = 0u; i < light_count; ++i) {
                Light l = frame.lights[i];
                if (l.shadow_cone.w < 0.0) {
                    continue;
                }
                vec3 lv = l.position.xyz - p;
                float dist2 = dot(lv, lv);
                float inv_r2 = sqrt(max(l.range.z, 1.0e-12));
                float r2 = dist2 * inv_r2;
                if (r2 >= 1.0) {
                    continue;
                }
                float edge = 1.0 - r2;
                float smooth_win = edge * edge;
                float d = sqrt(dist2);
                float atten = smooth_win / (dist2 + 0.55);
                if (atten <= 1.0e-5) {
                    continue;
                }
                vec3 L = lv / max(d, 1.0e-5);
                float cone = 1.0;
                if (l.position.w > 0.5) {
                    float cos_a = dot(normalize(l.direction.xyz), -L);
                    float c_lin = Saturate((cos_a - l.cone.x) * l.cone.y);
                    float c_sm = c_lin * c_lin * (3.0 - 2.0 * c_lin);
                    cone = pow(c_sm, max(l.cone.z, 1.10));
                    if (cone <= 1.0e-4) {
                        continue;
                    }
                }
                float cos_t = dot(ray_dir, L);
                float denom = max(1.0 + g2 - 2.0 * g * cos_t, 0.16);
                float hg = (1.0 - g2) / (12.5663706 * denom * sqrt(denom));
                float phase_w = mix(0.10, hg, 0.45);
                step_light += l.color.rgb * l.scales.y * atten * cone * phase_w;
            }
        }
        vec3 lit_scatter = step_light * exp_scale * light_gain;
        lit_scatter = lit_scatter / (vec3(1.0) + lit_scatter * 0.85);
        float alb_sat = max(albedo.r, max(albedo.g, albedo.b)) - min(albedo.r, min(albedo.g, albedo.b));
        float neut_k = 1.0 - smoothstep(0.06, 0.18, alb_sat);
        float lit_luma = dot(lit_scatter, vec3(0.299, 0.587, 0.114));
        lit_scatter = mix(lit_scatter, vec3(lit_luma), neut_k * 0.78);
        float top_lift = 0.72 + 0.42 * Saturate(dy * 0.9 + billow * 0.5);
        if (column > 0.0) {
            float cap = VolNoise3D(np * 0.86 + vec3(-0.47, 0.72, 0.13));
            float shadow = clamp(0.65 * cap + 0.35 * fbm, 0.0, 1.0);
            float depth = clamp(0.5 - (p.y - center.y) / (2.0 * extents.y), 0.0, 1.0);
            float optical = smoothstep(0.27, 0.77, shadow) * (1.15 + depth * 1.70);
            top_lift *= mix(1.0, 2.25 * exp(-optical), column);
        }
        vec3 radiance = (vec3(ambient) + lit_scatter) * albedo * top_lift;
        float step_trans = exp(-sigma * dt);
        inscatter += trans * radiance * (1.0 - step_trans);
        trans *= step_trans;
    }
}

vec3 ConceptPuffs(vec3 eye, vec3 ray_dir, float hit_dist) {
    vec3 sum = vec3(0.0);
    int count = int(frame.concept_puff[0].x + 0.5);
    float phase = frame.concept_puff[0].y;
    for (int i = 0; i < count; ++i) {
        vec4 ball = frame.concept_puff[1 + 2 * i];
        vec4 glow = frame.concept_puff[2 + 2 * i];
        vec3 rel = ball.xyz - eye;
        float along = dot(rel, ray_dir);
        float off = max(dot(rel, rel) - along * along, 0.0) / (ball.w * ball.w);
        if (off > 5.0) {
            continue;
        }
        float seen = 0.5 * (tanh(1.2 * clamp((hit_dist - along) / ball.w, -8.0, 8.0)) + tanh(1.2 * clamp(along / ball.w, -8.0, 8.0)));
        if (seen < 0.004) {
            continue;
        }
        float slot = floor(glow.w);
        vec3 drift = vec3(7.3 * slot, -phase, 0.31 * phase) + 0.35 * ball.xyz;
        float cloud = 0.0;
        float weight = 1.0e-4;
        for (int k = 0; k < 6; ++k) {
            float x = 0.56 * (float(k) - 2.5);
            float t = along + x * ball.w;
            float w = exp(-x * x) * smoothstep(0.0, 0.55, t) * Saturate((hit_dist - t) / ball.w + 0.6);
            if (w < 0.004) {
                continue;
            }
            vec3 q = (ray_dir * t - rel) * (1.45 / ball.w) + drift;
            cloud += w * (0.66 * VolNoise3D(q) + 0.34 * VolNoise3D(q * 2.07 + vec3(13.7, -7.3, 5.1)));
            weight += w;
        }
        cloud = mix(0.5, cloud / weight, smoothstep(0.0, 0.25, weight));
        sum += glow.rgb * (exp(-off) - 0.00674) * seen * mix(1.0, 1.75 * smoothstep(0.33, 0.67, cloud), (glow.w - slot) / 0.99);
    }
    return sum;
}

vec3 TppShoulder(vec3 x) {
    float a = pass.f0.x;
    float t = pass.f0.y;
    float c = pass.f0.z;
    float k = frame.display.z;
    if (HdrOutput() && frame.grade.y > 0.5) {
        float m = max(x.r, max(x.g, x.b));
        if (m <= t) {
            return x;
        }
        float s = m;
        if (k > 1.001) {
            float d = m - t;
            s += (k - 1.0) * d * d / (d + 1.0);
        }
        return x * ((t + c - 1.0 / (a * (s - t + c))) / m);
    }
    if (HdrOutput() && k > 1.001) {
        vec3 d = max(x - vec3(t), vec3(0.0));
        x += (k - 1.0) * d * d / (d + vec3(1.0));
    }
    vec3 curve = t + c - 1.0 / (a * (max(x, vec3(t)) - t + c));
    return mix(curve, x, vec3(lessThanEqual(x, vec3(t))));
}

void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    float depth = ImgFetch(IMG_DEPTH, pixel).x;
    uint tpp = pass.ids.z;
    View v = frame.views[pass.ids.x];
    vec3 color = vec3(0.0);
    float z = 1.0e9;
    if (depth <= 0.0) {
        if (tpp == 0u) {
            out_color = vec4(0.0);
            return;
        }
    } else {
        vec3 albedo = SrgbDecode(ImgFetch(IMG_ALBEDO, pixel).rgb);
        vec3 diffuse = ImgFetch(IMG_DIFFUSE, pixel).rgb;
        vec3 specular = ImgFetch(IMG_SPECULAR, pixel).rgb;
        float occlusion = pass.ids.y != 0u ? ImgFetch(IMG_AO_BLUR, pixel).x : 1.0;
        color = (diffuse * albedo + specular) * occlusion;
        z = ViewZ(v, depth);
    }
    if ((tpp & 1u) != 0u && depth <= 0.0 && (tpp & 4u) != 0u) {
        vec2 ndc = PixelNdc(v, gl_FragCoord.xy);
        vec2 taps[3] = vec2[3](ndc, clamp(ndc + vec2(0.3, -0.3), -1.0, 1.0), clamp(ndc - vec2(0.3, -0.3), -1.0, 1.0));
        float weights[3] = float[3](0.5, 0.25, 0.25);
        float fog_z = frame.fog[0].w;
        for (int i = 0; i < 3; ++i) {
            vec3 world_point = (v.inv_view * vec4(taps[i] * v.projection_param.xy * fog_z, fog_z, 1.0)).xyz;
            vec3 inscatter;
            float transmittance;
            TppFog(v.eye.xyz, world_point, inscatter, transmittance);
            color += weights[i] * inscatter;
        }
        color += MeshDither(gl_FragCoord.xy, v.temporal).y / 128.0;
    } else if ((tpp & 1u) != 0u) {
        float fog_z = clamp(z, 1.0, frame.fog[0].w);
        vec3 view_point = vec3(PixelNdc(v, gl_FragCoord.xy) * v.projection_param.xy * fog_z, fog_z);
        vec3 world_point = (v.inv_view * vec4(view_point, 1.0)).xyz;
        vec3 inscatter;
        float transmittance;
        TppFog(v.eye.xyz, world_point, inscatter, transmittance);
        color = color * transmittance + inscatter;
    }
    if (frame.fog[4].x > 1.0e-5 || frame.concept_vol[0].w > 1.0e-5 || frame.concept_puff[0].x > 0.5) {
        float march_z = depth > 0.0 ? z : max(frame.fog[4].w, 24.0);
        vec3 view_dir = normalize(vec3(PixelNdc(v, gl_FragCoord.xy) * v.projection_param.xy, 1.0));
        vec3 world_dir = normalize(mat3(v.inv_view) * view_dir);
        float ray_dist = march_z / max(view_dir.z, 0.1);
        if (frame.fog[4].x > 1.0e-5) {
            color += ConceptVolumetricHaze(v.eye.xyz, world_dir, ray_dist, gl_FragCoord.xy);
        }
        if (frame.concept_vol[0].w > 1.0e-5) {
            vec3 vol_inscatter;
            float vol_trans;
            ConceptVolumetricSmoke(v.eye.xyz, world_dir, ray_dist, gl_FragCoord.xy, vol_inscatter, vol_trans);
            color = color * vol_trans + vol_inscatter;
        }
        if (frame.concept_puff[0].x > 0.5) {
            color += ConceptPuffs(v.eye.xyz, world_dir, ray_dist);
        }
    }
    /* A NaN or infinite pixel from any lighting term would spread through the bloom chain as black blotches and poison the
       exposure measurement; the scene colour leaves here finite. */
    if (any(isnan(color)) || any(isinf(color))) {
        color = vec3(0.0);
    }
    float bloom_alpha = BloomAlpha(color);
    if ((tpp & 2u) != 0u) {
        color = TppShoulder(color);
    }
    out_color = vec4(color, bloom_alpha);
}
