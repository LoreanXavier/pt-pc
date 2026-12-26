#include "game/concept_loop.h"

#include <SDL3/SDL.h>
#include <stb_image.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <format>
#include <fstream>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>
#include <unordered_set>

#include "engine/assets/fmdl.h"
#include "engine/assets/gltf_model.h"
#include "engine/core/json.h"
#include "engine/core/log.h"
#include "engine/core/resource_path.h"
#include "engine/fs/mods.h"
#include "engine/fs/vfs.h"
#include "engine/platform/os.h"
#include "engine/platform/settings.h"
#include "engine/render/gpu_types.h"
#include "engine/render/model_cache.h"
#include "game/concept_content.h"
#include "game/game.h"
#include "engine/audio/sound_engine.h"
#include "engine/audio/wwise_bank.h"
#include "engine/audio/wem.h"
#include "game/lisa_date/lisa_date_audio.h"
#include "game/script_host.h"

namespace pt::game {
namespace {

constexpr const char* kOpenSetGlbPath = "models/open_set_v015.glb";
constexpr const char* kOpenSetLightsPath = "open_set_lights_v003.json";
constexpr const char* kSet1EGlbPath = "models/set_1e_v006.glb";
constexpr const char* kSwarmDecalsGlbPath = "models/swarm_decals_v5.glb";
constexpr const char* kSwarmPath = "props/swarm/centipedes_v15.json";
constexpr float kSet1ENearSeamZ = 7.2000f;
constexpr float kSchoolThresholdZ = 6.92f;
constexpr float kSet1EFarSeamZ = 15.5000f;
constexpr const char* kToySetGlbPath = "models/toy_set_v005.glb";
constexpr const char* kToySetLightsPath = "toy_set_lights.json";
constexpr const char* kEndSetGlbPath = "models/end_set_v012.glb";
constexpr float kOpenSetZSplit = 15.50f;
constexpr float kOpenSetXClipMin = -5.00f;
constexpr float kOpenWattsToLumen = 260.0f;
constexpr float kOpenEmissiveScale = 165.0f;
constexpr float kToyPointWattsToLumen = 38.0f;
constexpr float kToyAreaWattsToLumen = 54.0f;
constexpr float kToyMistEmissiveScale = 58.0f;
constexpr float kToyBulbEmissiveScale = 15.0f;

Vertex LerpVertex(const Vertex& a, const Vertex& b, float t) {
    Vertex out = a;
    out.position = glm::mix(a.position, b.position, t);
    glm::vec3 n = glm::mix(a.normal, b.normal, t);
    out.normal = glm::length(n) > 1e-6f ? glm::normalize(n) : a.normal;
    glm::vec3 tg = glm::mix(glm::vec3(a.tangent), glm::vec3(b.tangent), t);
    tg = glm::length(tg) > 1e-6f ? glm::normalize(tg) : glm::vec3(a.tangent);
    out.tangent = glm::vec4(tg, a.tangent.w);
    out.uv0 = glm::mix(a.uv0, b.uv0, t);
    out.uv1 = glm::mix(a.uv1, b.uv1, t);
    out.color = glm::mix(a.color, b.color, t);
    return out;
}

void ClipTriangleZMin(const Vertex& v0, const Vertex& v1, const Vertex& v2, float z_min,
                      std::vector<Vertex>& out_verts, std::vector<uint32_t>& out_inds, uint32_t base_v) {
    const Vertex in[3] = {v0, v1, v2};
    Vertex poly[4];
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        const Vertex& a = in[i];
        const Vertex& b = in[(i + 1) % 3];
        const bool a_in = a.position.z >= z_min;
        const bool b_in = b.position.z >= z_min;
        if (a_in && b_in) {
            poly[count++] = b;
        } else if (a_in && !b_in) {
            const float denom = a.position.z - b.position.z;
            const float t = std::abs(denom) > 1e-6f ? std::clamp((a.position.z - z_min) / denom, 0.0f, 1.0f) : 0.0f;
            poly[count++] = LerpVertex(a, b, t);
        } else if (!a_in && b_in) {
            const float denom = b.position.z - a.position.z;
            const float t = std::abs(denom) > 1e-6f ? std::clamp((z_min - a.position.z) / denom, 0.0f, 1.0f) : 0.0f;
            poly[count++] = LerpVertex(a, b, t);
            poly[count++] = b;
        }
    }
    if (count < 3) return;
    const uint32_t i0 = static_cast<uint32_t>(out_verts.size()) - base_v;
    for (int k = 0; k < count; ++k) out_verts.push_back(poly[k]);
    out_inds.push_back(i0);
    out_inds.push_back(i0 + 1);
    out_inds.push_back(i0 + 2);
    if (count == 4) {
        out_inds.push_back(i0);
        out_inds.push_back(i0 + 2);
        out_inds.push_back(i0 + 3);
    }
}

void ClipGeomTriZMin(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, float z_min,
                     std::vector<GeomTriangle>& out) {
    const glm::vec3 in[3] = {a, b, c};
    glm::vec3 poly[4];
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        const glm::vec3& p = in[i];
        const glm::vec3& q = in[(i + 1) % 3];
        const bool p_in = p.z >= z_min;
        const bool q_in = q.z >= z_min;
        if (p_in && q_in) {
            poly[count++] = q;
        } else if (p_in && !q_in) {
            const float d = p.z - q.z;
            const float t = std::abs(d) > 1e-6f ? std::clamp((p.z - z_min) / d, 0.0f, 1.0f) : 0.0f;
            poly[count++] = glm::mix(p, q, t);
        } else if (!p_in && q_in) {
            const float d = q.z - p.z;
            const float t = std::abs(d) > 1e-6f ? std::clamp((z_min - p.z) / d, 0.0f, 1.0f) : 0.0f;
            poly[count++] = glm::mix(p, q, t);
            poly[count++] = q;
        }
    }
    if (count < 3) return;
    auto push_tri = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 p2) {
        GeomTriangle gt;
        gt.a = p0;
        gt.b = p1;
        gt.c = p2;
        gt.node = 0;
        gt.shape_flags = 0x200;
        gt.tags = 0x700;
        out.push_back(gt);
    };
    push_tri(poly[0], poly[1], poly[2]);
    if (count == 4) push_tri(poly[0], poly[2], poly[3]);
}

void ClipTriangleZMax(const Vertex& v0, const Vertex& v1, const Vertex& v2, float z_max,
                      std::vector<Vertex>& out_verts, std::vector<uint32_t>& out_inds, uint32_t base_v) {
    const Vertex in[3] = {v0, v1, v2};
    Vertex poly[4];
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        const Vertex& a = in[i];
        const Vertex& b = in[(i + 1) % 3];
        const bool a_in = a.position.z <= z_max;
        const bool b_in = b.position.z <= z_max;
        if (a_in && b_in) {
            poly[count++] = b;
        } else if (a_in && !b_in) {
            const float denom = b.position.z - a.position.z;
            const float t = std::abs(denom) > 1e-6f ? std::clamp((z_max - a.position.z) / denom, 0.0f, 1.0f) : 0.0f;
            poly[count++] = LerpVertex(a, b, t);
        } else if (!a_in && b_in) {
            const float denom = a.position.z - b.position.z;
            const float t = std::abs(denom) > 1e-6f ? std::clamp((a.position.z - z_max) / denom, 0.0f, 1.0f) : 0.0f;
            poly[count++] = LerpVertex(a, b, t);
            poly[count++] = b;
        }
    }
    if (count < 3) return;
    const uint32_t i0 = static_cast<uint32_t>(out_verts.size()) - base_v;
    for (int k = 0; k < count; ++k) out_verts.push_back(poly[k]);
    out_inds.push_back(i0);
    out_inds.push_back(i0 + 1);
    out_inds.push_back(i0 + 2);
    if (count == 4) {
        out_inds.push_back(i0);
        out_inds.push_back(i0 + 2);
        out_inds.push_back(i0 + 3);
    }
}

void ClipGeomTriZMax(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, float z_max,
                     std::vector<GeomTriangle>& out) {
    const glm::vec3 in[3] = {a, b, c};
    glm::vec3 poly[4];
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        const glm::vec3& p = in[i];
        const glm::vec3& q = in[(i + 1) % 3];
        const bool p_in = p.z <= z_max;
        const bool q_in = q.z <= z_max;
        if (p_in && q_in) {
            poly[count++] = q;
        } else if (p_in && !q_in) {
            const float d = q.z - p.z;
            const float t = std::abs(d) > 1e-6f ? std::clamp((z_max - p.z) / d, 0.0f, 1.0f) : 0.0f;
            poly[count++] = glm::mix(p, q, t);
        } else if (!p_in && q_in) {
            const float d = p.z - q.z;
            const float t = std::abs(d) > 1e-6f ? std::clamp((p.z - z_max) / d, 0.0f, 1.0f) : 0.0f;
            poly[count++] = glm::mix(p, q, t);
            poly[count++] = q;
        }
    }
    if (count < 3) return;
    auto push_tri = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 p2) {
        GeomTriangle gt;
        gt.a = p0;
        gt.b = p1;
        gt.c = p2;
        gt.node = 0;
        gt.shape_flags = 0x200;
        gt.tags = 0x700;
        out.push_back(gt);
    };
    push_tri(poly[0], poly[1], poly[2]);
    if (count == 4) push_tri(poly[0], poly[2], poly[3]);
}

void ClipFmdlExcludeOpenSet(FmdlModel& parsed, float z_split = kOpenSetZSplit, float x_min = kOpenSetXClipMin) {
    MeshData dst;
    dst.name = parsed.mesh.name;
    dst.groups = parsed.mesh.groups;
    std::vector<FmdlMeshInfo> dst_meshes;
    const auto& src_v = parsed.mesh.vertices;
    const auto& src_i = parsed.mesh.indices;
    size_t kept_tris = 0;
    size_t dropped_tris = 0;

    for (size_t si = 0; si < parsed.mesh.submeshes.size(); ++si) {
        const SubMesh& sub = parsed.mesh.submeshes[si];
        const uint32_t base_v = static_cast<uint32_t>(dst.vertices.size());
        const uint32_t first_i = static_cast<uint32_t>(dst.indices.size());
        for (uint32_t k = 0; k + 2 < sub.index_count; k += 3) {
            const size_t i0 = static_cast<size_t>(sub.vertex_offset) + src_i[sub.first_index + k];
            const size_t i1 = static_cast<size_t>(sub.vertex_offset) + src_i[sub.first_index + k + 1];
            const size_t i2 = static_cast<size_t>(sub.vertex_offset) + src_i[sub.first_index + k + 2];
            if (i0 >= src_v.size() || i1 >= src_v.size() || i2 >= src_v.size()) continue;
            const Vertex& v0 = src_v[i0];
            const Vertex& v1 = src_v[i1];
            const Vertex& v2 = src_v[i2];
            const float max_x = std::max({v0.position.x, v1.position.x, v2.position.x});
            const float min_z = std::min({v0.position.z, v1.position.z, v2.position.z});
            const float max_z = std::max({v0.position.z, v1.position.z, v2.position.z});
            if (max_x <= x_min || min_z >= z_split) {
                const uint32_t o = static_cast<uint32_t>(dst.vertices.size()) - base_v;
                dst.vertices.push_back(v0);
                dst.vertices.push_back(v1);
                dst.vertices.push_back(v2);
                dst.indices.push_back(o);
                dst.indices.push_back(o + 1);
                dst.indices.push_back(o + 2);
                ++kept_tris;
            } else if (max_z <= z_split) {
                ++dropped_tris;
            } else {
                const size_t before = dst.indices.size();
                ClipTriangleZMin(v0, v1, v2, z_split, dst.vertices, dst.indices, base_v);
                kept_tris += (dst.indices.size() - before) / 3;
            }
        }
        const uint32_t ic = static_cast<uint32_t>(dst.indices.size()) - first_i;
        if (ic == 0) continue;
        SubMesh out_sub = sub;
        out_sub.first_index = first_i;
        out_sub.index_count = ic;
        out_sub.vertex_offset = static_cast<int32_t>(base_v);
        dst.submeshes.push_back(out_sub);
        if (si < parsed.meshes.size()) {
            FmdlMeshInfo info = parsed.meshes[si];
            info.vertex_count = static_cast<uint32_t>(dst.vertices.size()) - base_v;
            info.index_count = ic;
            dst_meshes.push_back(info);
        }
    }
    if (!dst.vertices.empty()) {
        dst.bounds_min = glm::vec3(1e30f);
        dst.bounds_max = glm::vec3(-1e30f);
        for (const Vertex& v : dst.vertices) {
            dst.bounds_min = glm::min(dst.bounds_min, v.position);
            dst.bounds_max = glm::max(dst.bounds_max, v.position);
        }
    }
    parsed.mesh = std::move(dst);
    parsed.meshes = std::move(dst_meshes);
    LogInfo("concept: clipped legacy hallway_static to Seg 2-4 (kept {} tris, dropped {} Seg 1 tris)", kept_tris, dropped_tris);
}

std::optional<std::vector<uint8_t>> ReadBinaryFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return std::nullopt;
    const auto sz = in.tellg();
    if (sz <= 0) return std::nullopt;
    std::vector<uint8_t> out(static_cast<size_t>(sz));
    in.seekg(0);
    in.read(reinterpret_cast<char*>(out.data()), sz);
    if (!in) return std::nullopt;
    return out;
}

std::optional<std::vector<uint8_t>> ReadModelFile(const std::filesystem::path& path) {
    auto bytes = ReadBinaryFile(path);
    std::string error;
    if (bytes && !RestoreConceptModel(*bytes, path.parent_path(), &error)) {
        LogWarn("concept: {}: {}", pt::os::PathToUtf8(path), error);
        return std::nullopt;
    }
    return bytes;
}

std::optional<std::string> ReadTextFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

glm::vec2 ReadVec2(const json::Value* v, glm::vec2 fallback) {
    if (!v || v->Size() < 2) return fallback;
    return glm::vec2(static_cast<float>(v->At(0)->number),
                     static_cast<float>(v->At(1)->number));
}

glm::vec3 ReadVec3(const json::Value* v, glm::vec3 fallback) {
    if (!v || v->Size() < 3) return fallback;
    return glm::vec3(static_cast<float>(v->At(0)->number),
                     static_cast<float>(v->At(1)->number),
                     static_cast<float>(v->At(2)->number));
}

glm::quat ReadQuat(const json::Value* v, glm::quat fallback) {
    if (!v || v->Size() < 4) return fallback;
    glm::quat q(static_cast<float>(v->At(3)->number),
                static_cast<float>(v->At(0)->number),
                static_cast<float>(v->At(1)->number),
                static_cast<float>(v->At(2)->number));
    const float len = glm::length(q);
    return len > 1e-6f ? (q / len) : fallback;
}

void ReadRigidFrames(const json::Value& pe, RigidPartAnim& part) {
    if (const json::Value* frames = pe.Find("frames"); frames && frames->IsArray()) {
        part.positions.reserve(frames->Size());
        part.rotations.reserve(frames->Size());
        part.scales.reserve(frames->Size());
        for (size_t f = 0; f < frames->Size(); ++f) {
            const json::Value& fr = *frames->At(f);
            part.positions.push_back(ReadVec3(fr.Find("pos"), glm::vec3(0.0f)));
            part.rotations.push_back(ReadQuat(fr.Find("rot"), glm::quat(1.0f, 0.0f, 0.0f, 0.0f)));
            part.scales.push_back(ReadVec3(fr.Find("scale"), glm::vec3(1.0f)));
        }
    }
}

std::string JoinRelPath(const std::string& parent_rel, const std::string& child) {
    if (child.empty()) return {};
    if (child.starts_with("/") || child.find(':') != std::string::npos) return child;
    const size_t slash = parent_rel.find_last_of("/\\");
    if (slash == std::string::npos) return child;
    return parent_rel.substr(0, slash + 1) + child;
}

glm::mat4 ComposeTransform(glm::vec3 pos, glm::vec3 rot_deg, glm::vec3 scale) {
    glm::mat4 m(1.0f);
    m = glm::translate(m, pos);
    m = glm::rotate(m, glm::radians(rot_deg.y), glm::vec3(0.0f, 1.0f, 0.0f));
    m = glm::rotate(m, glm::radians(rot_deg.x), glm::vec3(1.0f, 0.0f, 0.0f));
    m = glm::rotate(m, glm::radians(rot_deg.z), glm::vec3(0.0f, 0.0f, 1.0f));
    m = glm::scale(m, scale);
    return m;
}

std::filesystem::path FindLuaScriptPath(const std::filesystem::path& content_dir) {
    std::error_code ec;
    for (const auto& dir : {content_dir, ExecutableDir() / "concept"}) {
        if (std::filesystem::is_regular_file(dir / "loop_concept.lua", ec)) return dir / "loop_concept.lua";
    }
    return {};
}

}

bool LoadVertexAnimCache(const std::filesystem::path& path, VertexAnimCache& out, std::string* error) {
    out = VertexAnimCache{};
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    const std::streamoff length = stream.tellg();
    if (length < 0) {
        if (error) *error = "cannot read vertex animation cache file";
        return false;
    }
    std::array<uint8_t, 48> header;
    stream.seekg(0);
    if (!stream.read(reinterpret_cast<char*>(header.data()), header.size())) {
        if (error) *error = "short vertex animation header";
        return false;
    }
    const bool swept = std::memcmp(header.data(), "PTSWP001", 8) == 0;
    const bool packed = std::memcmp(header.data(), "PTVAC002", 8) == 0;
    if (!swept && !packed && std::memcmp(header.data(), "PTVAC001", 8) != 0) {
        if (error) *error = "invalid vertex animation header";
        return false;
    }
    const uint8_t* p = header.data() + 8;
    auto read_u32 = [&]() {
        uint32_t v = 0;
        std::memcpy(&v, p, sizeof(v));
        p += sizeof(v);
        return v;
    };
    auto read_f32 = [&]() {
        float v = 0.0f;
        std::memcpy(&v, p, sizeof(v));
        p += sizeof(v);
        return v;
    };
    out.vertex_count = read_u32();
    out.frame_count = read_u32();
    out.fps = read_f32();
    out.start_frame = read_f32();
    const float min_x = read_f32();
    const float min_y = read_f32();
    const float min_z = read_f32();
    const float max_x = read_f32();
    const float max_y = read_f32();
    const float max_z = read_f32();
    out.bounds_min = glm::vec3(min_x, min_y, min_z);
    out.bounds_max = glm::vec3(max_x, max_y, max_z);
    uint64_t available = static_cast<uint64_t>(length) - header.size();
    const auto reject = [&]() {
        if (error) *error = swept ? "invalid PTSWP001 payload" : "truncated PTVAC001 payload";
        out = VertexAnimCache{};
        return false;
    };
    if (!out.vertex_count || !out.frame_count) return reject();
    if (packed) {
        if (ReadConceptFrames(stream, available, out)) return true;
        if (error) *error = "damaged PTVAC002 payload";
        out = VertexAnimCache{};
        return false;
    }
    uint64_t stride = uint64_t{out.vertex_count} * 6;
    if (swept) {
        static_assert(sizeof(glm::vec4) == 4 * sizeof(float));
        auto& width = out.ring_width;
        const uint64_t bytes = uint64_t{out.vertex_count} * sizeof(glm::vec4);
        if (available < sizeof(width) + bytes || out.vertex_count > out.profile.max_size() ||
            !stream.read(reinterpret_cast<char*>(&width), sizeof(width)) ||
            width < 4 || out.vertex_count % width != 0) return reject();
        stride = (out.vertex_count / width) * VertexAnimCache::kRingFloats;
        available -= sizeof(width) + bytes;
        if (out.frame_count > available / sizeof(float) / stride) return reject();
        out.profile.resize(out.vertex_count);
        if (!stream.read(reinterpret_cast<char*>(out.profile.data()), static_cast<std::streamsize>(bytes)))
            return reject();
    }
    if (out.frame_count > available / sizeof(float) / stride || out.frame_count > out.frames.max_size() / stride)
        return reject();
    out.frames.resize(static_cast<size_t>(stride * out.frame_count));
    const auto count = static_cast<std::streamsize>(out.frames.size() * sizeof(float));
    if (!stream.read(reinterpret_cast<char*>(out.frames.data()), count)) return reject();
    return true;
}

void VertexAnimCache::AddTangentSubmesh(const MeshData& mesh, const SubMesh& sub) {
    const size_t start = sub.first_index;
    if (mesh.vertices.size() != vertex_count || sub.vertex_offset < 0 ||
        start > mesh.indices.size() || sub.index_count > mesh.indices.size() - start) return;
    const size_t base = static_cast<size_t>(sub.vertex_offset);
    if (base >= vertex_count) return;
    const size_t end = start + sub.index_count;
    tangent_faces.reserve(tangent_faces.size() + sub.index_count / 3);
    for (size_t j = start; j + 2 < end; j += 3) {
        const uint32_t ia = mesh.indices[j], ib = mesh.indices[j + 1], ic = mesh.indices[j + 2];
        if (std::max({ia, ib, ic}) >= vertex_count - base) continue;
        const uint32_t a = static_cast<uint32_t>(base + ia);
        const uint32_t b = static_cast<uint32_t>(base + ib);
        const uint32_t c = static_cast<uint32_t>(base + ic);
        const glm::vec2 du = mesh.vertices[b].uv0 - mesh.vertices[a].uv0;
        const glm::vec2 dv = mesh.vertices[c].uv0 - mesh.vertices[a].uv0;
        const float det = du.x * dv.y - du.y * dv.x;
        if (std::abs(det) <= 1e-12f) continue;
        tangent_faces.push_back({a, b, c, dv.y / det, -du.y / det});
        if (tangent_mask.empty()) tangent_mask.resize(vertex_count);
        tangent_mask[a] = tangent_mask[b] = tangent_mask[c] = 1;
    }
}

static void PrepareAnimatedTangents(VertexAnimCache& cache, const MeshData& mesh,
                                    const std::vector<std::string>& names, const json::Value* materials) {
    if (!materials || !cache.tangent_faces.empty()) return;
    const size_t count = std::min(names.size(), mesh.submeshes.size());
    for (size_t i = 0; i < count; ++i) {
        const auto* config = materials->Find(names[i]);
        if (config && config->Bool("animated_tangents", false)) {
            cache.AddTangentSubmesh(mesh, mesh.submeshes[i]);
        }
    }
}

void VertexAnimCache::SampleFrame(float frame, std::vector<Vertex>& dst, const std::vector<Vertex>& base) const {
    if (!Valid() || base.size() != vertex_count) return;
    if (dst.size() != base.size()) dst = base;
    const float local = std::clamp(frame - start_frame, 0.0f, static_cast<float>(frame_count - 1));
    const uint32_t f0 = static_cast<uint32_t>(std::floor(local));
    const uint32_t f1 = std::min(f0 + 1u, frame_count - 1u);
    const float alpha = local - static_cast<float>(f0);
    if (ring_width) {
        const size_t stride = (vertex_count / ring_width) * kRingFloats;
        const float* a = frames.data() + stride * f0;
        const float* b = frames.data() + stride * f1;
        const auto unit = [](glm::vec3 v, glm::vec3 fallback) {
            const float len2 = glm::dot(v, v);
            return len2 > 1e-23f ? v * glm::inversesqrt(len2) : fallback;
        };
        for (size_t start = 0; start < vertex_count; start += ring_width, a += kRingFloats, b += kRingFloats) {
            const auto sample = [&](int k) { return a[k] + alpha * (b[k] - a[k]); };
            const glm::vec3 p(sample(0), sample(1), sample(2));
            const glm::vec3 u(sample(3), sample(4), sample(5));
            const glm::vec3 v(sample(6), sample(7), sample(8));
            const glm::vec3 axis = unit(glm::cross(u, v), glm::vec3(0, 0, 1));
            const float radial = sample(9);
            const glm::vec3 axial = axis * sample(10);
            for (size_t i = start; i < start + ring_width; ++i) {
                const glm::vec4 q = profile[i];
                const glm::vec3 tangent = unit(q.z * u + q.w * v, glm::vec3(1, 0, 0));
                dst[i].position = p + q.x * u + q.y * v;
                dst[i].normal = unit(radial * glm::cross(tangent, axis) + axial, base[i].normal);
                dst[i].tangent = glm::vec4(tangent, 1.0f);
            }
        }
        return;
    }
    const size_t stride = static_cast<size_t>(vertex_count) * 6u;
    const float* d0 = frames.data() + static_cast<size_t>(f0) * stride;
    const float* d1 = frames.data() + static_cast<size_t>(f1) * stride;

    for (uint32_t i = 0; i < vertex_count; ++i) {
        const size_t o = static_cast<size_t>(i) * 6u;
        Vertex& v = dst[i];
        v = base[i];
        if (alpha <= 1e-4f || f0 == f1) {
            v.position = glm::vec3(d0[o + 0], d0[o + 1], d0[o + 2]);
            v.normal = glm::vec3(d0[o + 3], d0[o + 4], d0[o + 5]);
        } else {
            const float w0 = 1.0f - alpha;
            v.position = glm::vec3(d0[o + 0] * w0 + d1[o + 0] * alpha,
                                   d0[o + 1] * w0 + d1[o + 1] * alpha,
                                   d0[o + 2] * w0 + d1[o + 2] * alpha);
            glm::vec3 n(d0[o + 3] * w0 + d1[o + 3] * alpha,
                        d0[o + 4] * w0 + d1[o + 4] * alpha,
                        d0[o + 5] * w0 + d1[o + 5] * alpha);
            const float nl = glm::length(n);
            v.normal = nl > 1e-6f ? (n / nl) : glm::vec3(0.0f, 1.0f, 0.0f);
        }
    }

    if (!tangent_faces.empty()) {
        for (uint32_t i = 0; i < vertex_count; ++i) {
            if (tangent_mask[i]) dst[i].tangent = glm::vec4(0, 0, 0, base[i].tangent.w);
        }
        for (const auto& face : tangent_faces) {
            const glm::vec3 origin = dst[face.a].position;
            const glm::vec4 t((dst[face.b].position - origin) * face.b_weight +
                              (dst[face.c].position - origin) * face.c_weight, 0.0f);
            dst[face.a].tangent += t;
            dst[face.b].tangent += t;
            dst[face.c].tangent += t;
        }
    }
    for (Vertex& v : dst) {
        glm::vec3 t(v.tangent.x, v.tangent.y, v.tangent.z);
        t = t - v.normal * glm::dot(v.normal, t);
        const float tl = glm::length(t);
        if (tl > 1e-6f) {
            t /= tl;
        } else {
            t = glm::normalize(glm::cross(std::abs(v.normal.y) < 0.99f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f), v.normal));
        }
        v.tangent = glm::vec4(t, v.tangent.w);
    }
}

glm::mat4 RigidPartAnim::SampleTransform(float frame) const {
    const size_t n = positions.size();
    if (n == 0) return glm::mat4(1.0f);
    glm::vec3 p = positions[0];
    glm::quat q = rotations.size() > 0 ? rotations[0] : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    glm::vec3 s = scales.size() > 0 ? scales[0] : glm::vec3(1.0f);
    if (n > 1) {
        const float local = std::clamp(frame - start_frame, 0.0f, static_cast<float>(n - 1));
        const size_t f0 = static_cast<size_t>(std::floor(local));
        const size_t f1 = std::min(f0 + 1, n - 1);
        const float alpha = local - static_cast<float>(f0);
        if (alpha <= 1e-4f || f0 == f1) {
            p = positions[f0];
            if (f0 < rotations.size()) q = rotations[f0];
            if (f0 < scales.size()) s = scales[f0];
        } else {
            p = glm::mix(positions[f0], positions[f1], alpha);
            if (f1 < rotations.size()) {
                glm::quat q1 = rotations[f1];
                if (glm::dot(rotations[f0], q1) < 0.0f) q1 = -q1;
                q = glm::normalize(glm::slerp(rotations[f0], q1, alpha));
            }
            if (f1 < scales.size()) s = glm::mix(scales[f0], scales[f1], alpha);
        }
    }
    return glm::translate(glm::mat4(1.0f), p) * glm::mat4_cast(q) * glm::scale(glm::mat4(1.0f), s);
}

std::filesystem::path ResolveConceptContentDir(const std::filesystem::path& explicit_override) {
    if (!explicit_override.empty()) return explicit_override;
    if (const std::string dir = pt::os::GetEnv("PT_CONCEPT_DIR"); !dir.empty()) return pt::os::PathFromUtf8(dir);
    return ExecutableDir() / "concept";
}

bool ConceptContentReady(const std::filesystem::path& content_dir) {
    if (content_dir.empty()) return false;
    std::error_code ec;
    return std::filesystem::is_regular_file(content_dir / "scene.json", ec);
}

float ConceptLoop::FrameFovY(float fov_y, float display_aspect) {
    constexpr float source_aspect = 640.0f / 360.0f;
    if (display_aspect <= 0.0f || display_aspect == source_aspect) return fov_y;
    const float picture_width = std::min(display_aspect, kFrameAspect);
    return 2.0f * std::atan(std::tan(fov_y * 0.5f) * (source_aspect / picture_width));
}

ConceptLoop::ConceptLoop(Game& game, Vfs& vfs, ModelCache& models)
    : game_(game), vfs_(vfs), models_(models) {}

ConceptLoop::~ConceptLoop() {
    Stop();
    CancelAsyncPreload();
    DestroyOwnedMeshes(false);
    FlushDeferredMeshes();
}

std::filesystem::path ConceptLoop::ResolveAssetPath(const std::string& rel_path) const {
    if (rel_path.empty()) return {};
    const std::filesystem::path rel = pt::os::PathFromUtf8(rel_path);
    std::error_code ec;
    if (rel.is_absolute() && std::filesystem::is_regular_file(rel, ec)) {
        return rel;
    }
    return content_dir_ / rel;
}

void ApplyConceptMaterialPreUpload(FmdlModel& parsed, const json::Value* materials_cfg,
                                   const std::vector<std::string>& sub_mat_names) {
    if (!materials_cfg || !materials_cfg->IsObject()) return;
    auto bind_vfs_slot = [](FmdlMaterial& mat, std::string_view prefix, const char* default_key, const std::string& vfs_path) {
        bool replaced = false;
        for (auto& [slot, path] : mat.textures) {
            if (slot.starts_with(prefix)) {
                path = vfs_path;
                replaced = true;
            }
        }
        if (!replaced) {
            mat.textures.emplace_back(default_key, vfs_path);
        }
    };
    for (FmdlMaterial& mat : parsed.materials) {
        const json::Value* mc = materials_cfg->Find(mat.name);
        if (!mc || !mc->IsObject()) continue;
        if (const std::string v = mc->String("vfs_albedo"); !v.empty()) {
            bind_vfs_slot(mat, "Base_Tex", "Base_Tex_SRGB", v);
            mat.base_color = v;
        }
        if (const std::string v = mc->String("vfs_normal"); !v.empty()) {
            bind_vfs_slot(mat, "NormalMap_Tex", "NormalMap_Tex_NRM", v);
            mat.normal_map = v;
        }
        if (const std::string v = mc->String("vfs_srm"); !v.empty()) {
            bind_vfs_slot(mat, "SpecularMap_Tex", "SpecularMap_Tex_LIN", v);
            mat.specular_map = v;
        }
        const std::string type = mc->String("type");
        const bool alpha_cov = mc->Bool("alpha_coverage", type == "alpha_coverage" || type == "hair");
        if (alpha_cov) {
            for (auto& [slot, path] : mat.textures) {
                if (slot.starts_with("Base_Tex") && !path.empty() && !path.ends_with("_acov")) {
                    if (auto bytes = mods::ReadOverride(path + ".png")) {
                        const std::string acov_path = path + "_acov";
                        mods::RegisterGenerated(acov_path + ".png", std::move(*bytes));
                        path = acov_path;
                        mat.base_color = acov_path;
                    }
                }
            }
        }
    }
    const size_t n = std::min(parsed.meshes.size(), sub_mat_names.size());
    for (size_t i = 0; i < n; ++i) {
        const json::Value* mc = materials_cfg->Find(sub_mat_names[i]);
        if (!mc || !mc->IsObject()) continue;
        const std::string type = mc->String("type");
        const bool has_dither = mc->Find("dither_alpha") != nullptr;
        const bool dither = has_dither ? mc->Bool("dither_alpha", false) : (type == "hair");
        const bool has_atest = mc->Find("alpha_test") != nullptr;
        const bool atest = has_atest ? mc->Bool("alpha_test", false) : (type == "hair" || type == "alpha_coverage");
        uint32_t& flags = parsed.meshes[i].render_flags;
        if (dither) {
            flags = (flags | 0x80u) & ~0x4000u;
        } else if (atest) {
            flags |= 0x80u | 0x4000u;
        } else if (type == "skin" || type == "eye" || type == "generic" || type == "wet_organic") {
            flags &= ~0x80u;
        }
        if (mc->Find("double_sided")) {
            if (mc->Bool("double_sided", false)) flags |= 0x20u;
            else flags &= ~0x20u;
        } else if (type == "hair" || type == "alpha_coverage") {
            flags |= 0x20u;
        }
        if (mc->Find("cast_shadow")) {
            if (!mc->Bool("cast_shadow", true)) flags |= 0x100u;
            else flags &= ~0x100u;
        } else if (type == "alpha_coverage") {
            flags |= 0x100u;
        }
    }
}

void ApplyConceptMaterialPostUpload(TextureManager& textures, const GpuMesh& mesh,
                                    const std::vector<std::string>& sub_mat_names, const json::Value* materials_cfg) {
    if (!materials_cfg || !materials_cfg->IsObject()) return;
    bool updated = false;
    const size_t n = std::min(mesh.submeshes.size(), sub_mat_names.size());
    for (size_t i = 0; i < n; ++i) {
        const json::Value* mc = materials_cfg->Find(sub_mat_names[i]);
        if (!mc || !mc->IsObject()) continue;
        const MaterialGpu* cur = textures.Material(mesh.submeshes[i].material);
        if (!cur) continue;
        MaterialGpu mg = *cur;
        const std::string type = mc->String("type");
        const float nrm_scale = static_cast<float>(mc->Number("normal_scale", 0.0));
        if (nrm_scale > 0.0f) {
            mg.indices.y = nrm_scale;
        }
        if (type == "skin") {
            mg.flags = (mg.flags | gpu::kMatConceptProp) & ~(gpu::kMatAlphaTest | gpu::kMatAlphaDither);
            mg.params.x = 0.0f;
            mg.params.y = static_cast<float>(mc->Number("sss_strength", 0.75));
            mg.params.z = static_cast<float>(mc->Number("spec_scale", 0.55));
            mg.params.w = 1.0f;
            mg.albedo_factor = glm::vec4(ReadVec3(mc->Find("albedo_tint"), glm::vec3(1.0f, 1.0f, 1.0f)),
                                         static_cast<float>(mc->Number("wrap", 0.45)));
            mg.extra.x = static_cast<float>(mc->Number("desaturate", 0.0));
            mg.extra.y = static_cast<float>(mc->Number("roughness_override", 0.0));
            mg.extra.z = static_cast<float>(mc->Number("roughness_floor", 0.56));
            mg.extra.w = static_cast<float>(mc->Number("roughness_scale", 1.0));
        } else if (type == "hair") {
            mg.flags |= gpu::kMatConceptProp;
            if (mc->Bool("dither_alpha", true)) mg.flags |= gpu::kMatAlphaTest | gpu::kMatAlphaDither;
            else mg.flags = (mg.flags | gpu::kMatAlphaTest) & ~gpu::kMatAlphaDither;
            if (mc->Bool("double_sided", true)) mg.flags |= gpu::kMatTwoSided;
            mg.params.x = static_cast<float>(mc->Number("alpha_scale", 1.0));
            mg.params.y = static_cast<float>(mc->Number("spec_scale", 0.65));
            mg.params.z = static_cast<float>(mc->Number("roughness", 0.55));
            mg.params.w = 2.0f;
            mg.albedo_factor = glm::vec4(ReadVec3(mc->Find("albedo_tint"), glm::vec3(1.0f, 1.0f, 1.0f)),
                                         static_cast<float>(mc->Number("shift_scale", 0.22)));
            mg.extra.x = static_cast<float>(mc->Number("alpha_min", 0.0));
            mg.extra.y = static_cast<float>(mc->Number("alpha_max", 0.0));
            mg.extra.z = static_cast<float>(mc->Number("desaturate", 0.0));
            mg.extra.w = static_cast<float>(mc->Number("shadow_alpha_cut", 0.94));
        } else if (type == "eye") {
            mg.flags = (mg.flags | gpu::kMatConceptProp) & ~(gpu::kMatAlphaTest | gpu::kMatAlphaDither);
            mg.params.x = 0.0f;
            mg.params.y = static_cast<float>(mc->Number("spec_scale", 1.0));
            mg.params.z = static_cast<float>(mc->Number("cornea_roughness", 0.10));
            mg.params.w = 3.0f;
            mg.albedo_factor = glm::vec4(ReadVec3(mc->Find("albedo_tint"), glm::vec3(1.0f, 1.0f, 1.0f)),
                                         static_cast<float>(mc->Number("wrap", 0.18)));
            mg.extra.x = mc->Bool("roughness_from_map", false) ? 1.0f : 0.0f;
            mg.extra.y = static_cast<float>(mc->Number("wetness", 1.0));
            mg.extra.z = static_cast<float>(mc->Number("warm_spec", 0.0));
            mg.extra.w = static_cast<float>(mc->Number("roughness_scale", 1.0));
        } else if (type == "alpha_coverage") {
            mg.flags |= gpu::kMatConceptProp | gpu::kMatAlphaTest;
            if (mc->Bool("dither_alpha", false)) mg.flags |= gpu::kMatAlphaDither;
            else mg.flags &= ~gpu::kMatAlphaDither;
            if (mc->Bool("double_sided", true)) mg.flags |= gpu::kMatTwoSided;
            mg.params.x = static_cast<float>(mc->Number("alpha_cutoff", 0.45));
            mg.params.y = static_cast<float>(mc->Number("spec_scale", 0.08));
            mg.params.z = static_cast<float>(mc->Number("roughness", 0.80));
            mg.params.w = 4.0f;
            mg.albedo_factor = glm::vec4(ReadVec3(mc->Find("albedo_tint"), glm::vec3(1.0f, 1.0f, 1.0f)), 0.0f);
            mg.extra.x = static_cast<float>(mc->Number("alpha_min", 0.0));
            mg.extra.y = static_cast<float>(mc->Number("alpha_max", 0.0));
            mg.extra.z = static_cast<float>(mc->Number("desaturate", 0.0));
            mg.extra.w = static_cast<float>(mc->Number("shadow_alpha_cut", 0.0));
        } else if (type == "wet_organic") {
            mg.flags = (mg.flags | gpu::kMatConceptProp) & ~(gpu::kMatAlphaTest | gpu::kMatAlphaDither);
            if (mc->Bool("double_sided", false)) mg.flags |= gpu::kMatTwoSided;
            const bool rough_from_map = mc->Bool("roughness_from_map", false);
            mg.params.x = 0.0f;
            mg.params.y = static_cast<float>(mc->Number("spec_scale", 0.95));
            mg.params.z = rough_from_map
                ? static_cast<float>(mc->Number("roughness_scale", 1.0))
                : static_cast<float>(mc->Number("roughness", 0.24));
            mg.params.w = 5.0f;
            mg.albedo_factor = glm::vec4(ReadVec3(mc->Find("albedo_tint"), glm::vec3(1.0f, 1.0f, 1.0f)),
                                         static_cast<float>(mc->Number("wrap", 0.06)));
            mg.extra.x = rough_from_map ? 1.0f : 0.0f;
            mg.extra.y = static_cast<float>(mc->Number("wetness", 1.0));
            mg.extra.z = static_cast<float>(mc->Number("coat_roughness", 0.12));
            mg.extra.w = static_cast<float>(mc->Number("roughness_floor", 0.06));
        } else if (type == "generic") {
            mg.flags = (mg.flags | gpu::kMatConceptProp) & ~(gpu::kMatAlphaTest | gpu::kMatAlphaDither);
            if (mc->Bool("double_sided", false)) mg.flags |= gpu::kMatTwoSided;
            mg.params.x = 0.0f;
            mg.params.y = static_cast<float>(mc->Number("spec_scale", -1.0));
            mg.params.z = static_cast<float>(mc->Number("roughness", 0.0));
            mg.params.w = 6.0f;
            mg.albedo_factor = glm::vec4(ReadVec3(mc->Find("albedo_tint"), glm::vec3(1.0f, 1.0f, 1.0f)),
                                         static_cast<float>(mc->Number("desaturate", 0.0)));
            const glm::vec2 alb_uv = ReadVec2(mc->Find("albedo_uv_scale"), glm::vec2(1.0f, 1.0f));
            const glm::vec2 nrm_uv = ReadVec2(mc->Find("normal_uv_scale"), glm::vec2(1.0f, 1.0f));
            mg.extra = glm::vec4(alb_uv.x, alb_uv.y, nrm_uv.x, nrm_uv.y);
        } else {
            continue;
        }
        textures.UpdateMaterial(mesh.submeshes[i].material, mg);
        updated = true;
    }
    if (updated) {
        textures.FlushMaterials();
    }
}

std::vector<std::string> CollectSubmeshMaterialNames(const FmdlModel& parsed) {
    std::vector<std::string> names;
    names.reserve(parsed.mesh.submeshes.size());
    for (const SubMesh& sub : parsed.mesh.submeshes) {
        names.push_back(sub.material < parsed.materials.size() ? parsed.materials[sub.material].name : std::string{});
    }
    return names;
}

struct ConceptLoop::MaterialConfig {
    const json::Value* root = nullptr;
};

const GpuMesh* ConceptLoop::LoadLocalGlb(const std::string& rel_path, const MaterialConfig* materials_cfg,
                                         const std::string& cache_scope, bool clip_open_set,
                                         std::vector<std::string>* out_sub_mat_names) {
    const json::Value* mat_root = materials_cfg ? materials_cfg->root : nullptr;
    const std::filesystem::path full = ResolveAssetPath(rel_path);
    const auto bytes = ReadModelFile(full);
    if (!bytes) {
        LogWarn("concept: missing model {}", pt::os::PathToUtf8(full));
        return nullptr;
    }
    const std::string clip_tag = clip_open_set ? "_seg234" : "";
    const std::string asset_key = cache_scope.empty()
        ? ("/Assets/concept/" + rel_path + clip_tag)
        : ("/Assets/concept/" + cache_scope + "::" + rel_path + clip_tag);
    FmdlModel parsed;
    std::string error;
    if (!LoadGltfModel(*bytes, asset_key, nullptr, parsed, &error)) {
        LogWarn("concept: failed to parse {}: {}", rel_path, error);
        return nullptr;
    }
    if (clip_open_set) {
        ClipFmdlExcludeOpenSet(parsed);
    }
    const std::vector<std::string> sub_mat_names = CollectSubmeshMaterialNames(parsed);
    ApplyConceptMaterialPreUpload(parsed, mat_root, sub_mat_names);
    const ModelEntry* entry = models_.Get(asset_key, &parsed);
    if (entry && entry->mesh) {
        ApplyConceptMaterialPostUpload(models_.Textures(), *entry->mesh, sub_mat_names, mat_root);
    }
    if (out_sub_mat_names) *out_sub_mat_names = sub_mat_names;
    return entry ? entry->mesh.get() : nullptr;
}

const GpuMesh* ConceptLoop::LoadVfsFmdl(const std::string& asset_path, const std::string& package_path) {
    if (!vfs_.ReadFile(asset_path) && !package_path.empty()) {
        vfs_.LoadPackage(package_path);
    }
    if (!vfs_.ReadFile(asset_path)) {
        LogWarn("concept: missing VFS model {} (package {})", asset_path, package_path);
        return nullptr;
    }
    const ModelEntry* entry = models_.Get(asset_path);
    if (!entry || !entry->mesh) {
        LogWarn("concept: failed to load VFS model {}", asset_path);
        return nullptr;
    }
    LogInfo("concept: loaded VFS model {} (bounds ({:.3f} {:.3f} {:.3f}) to ({:.3f} {:.3f} {:.3f}))",
            asset_path,
            entry->mesh->bounds_min.x, entry->mesh->bounds_min.y, entry->mesh->bounds_min.z,
            entry->mesh->bounds_max.x, entry->mesh->bounds_max.y, entry->mesh->bounds_max.z);
    return entry->mesh.get();
}

bool ConceptLoop::LoadAnimatedProp(const std::string& model_rel_path, const std::string& vac_rel_path, PropInstance& out,
                                   const MaterialConfig* materials_cfg, const std::string& cache_scope,
                                   const std::string& native_fmdl, const std::string& native_package) {
    const json::Value* mat_root = materials_cfg ? materials_cfg->root : nullptr;
    const std::filesystem::path full = ResolveAssetPath(model_rel_path);
    const auto bytes = ReadModelFile(full);
    if (!bytes) {
        LogWarn("concept: missing animated model {}", pt::os::PathToUtf8(full));
        return false;
    }
    const std::string asset_key = cache_scope.empty()
        ? ("/Assets/concept/" + model_rel_path)
        : ("/Assets/concept/" + cache_scope + "::" + model_rel_path);
    FmdlModel parsed;
    std::string error;
    if (!LoadGltfModel(*bytes, asset_key, nullptr, parsed, &error)) {
        LogWarn("concept: failed to parse animated {}: {}", model_rel_path, error);
        return false;
    }
    if (!native_fmdl.empty()) {
        if (!vfs_.ReadFile(native_fmdl) && !native_package.empty()) {
            vfs_.LoadPackage(native_package);
        }
        if (const auto fmdl_bytes = vfs_.ReadFile(native_fmdl)) {
            FmdlModel native_model;
            if (LoadFmdl(*fmdl_bytes, native_fmdl, native_model) && !native_model.materials.empty()) {
                for (FmdlMaterial& pm : parsed.materials) {
                    const std::string orig_name = pm.name;
                    if (parsed.materials.size() > 1 && orig_name != "hsh_skin_white_male" &&
                        orig_name.find("hsh_skin") == std::string::npos) {
                        continue;
                    }
                    pm = native_model.materials[0];
                    pm.name = orig_name;
                }
                LogInfo("concept: bound native in-game material from {} ({}, base={}, nrm={}, srm={}) onto {}",
                        native_fmdl, native_model.materials[0].shader, native_model.materials[0].base_color,
                        native_model.materials[0].normal_map, native_model.materials[0].specular_map, asset_key);
            } else {
                LogWarn("concept: failed to parse native_fmdl {} (falling back to GLB textures)", native_fmdl);
            }
        } else {
            LogWarn("concept: missing native_fmdl {} in VFS (falling back to GLB textures)", native_fmdl);
        }
    }
    const std::vector<std::string> sub_mat_names = CollectSubmeshMaterialNames(parsed);
    ApplyConceptMaterialPreUpload(parsed, mat_root, sub_mat_names);
    const ModelEntry* entry = models_.Get(asset_key, &parsed);
    if (!entry || !entry->mesh) {
        return false;
    }
    ApplyConceptMaterialPostUpload(models_.Textures(), *entry->mesh, sub_mat_names, mat_root);
    out.sub_mat_names = sub_mat_names;
    out.mat_scale.clear();
    auto vac = std::make_unique<VertexAnimCache>();
    const std::filesystem::path vac_full = ResolveAssetPath(vac_rel_path);
    if (!LoadVertexAnimCache(vac_full, *vac, &error)) {
        LogWarn("concept: failed to load vertex cache {}: {}", vac_rel_path, error);
        out.mesh = entry->mesh.get();
        return true;
    }
    if (vac->vertex_count != parsed.mesh.vertices.size()) {
        LogWarn("concept: vertex cache {} count {} != glb {} count {}",
                vac_rel_path, vac->vertex_count, model_rel_path, parsed.mesh.vertices.size());
        out.mesh = entry->mesh.get();
        return true;
    }
    MeshData dyn = parsed.mesh;
    dyn.submeshes = entry->mesh->submeshes;
    dyn.groups = entry->mesh->groups;
    dyn.bounds_min = vac->bounds_min;
    dyn.bounds_max = vac->bounds_max;
    std::unique_ptr<GpuMesh> owned = models_.Scene().Upload(dyn);
    if (!owned) {
        LogWarn("concept: failed to upload animated mesh {}", model_rel_path);
        out.mesh = entry->mesh.get();
        return true;
    }
    out.anim_fps = vac->fps > 1e-3f ? vac->fps : 29.97f;
    out.anim_start_frame = vac->start_frame;
    out.anim_frame = vac->start_frame;
    out.anim_frame_count = vac->frame_count;
    out.anim_dirty = true;
    PrepareAnimatedTangents(*vac, parsed.mesh, sub_mat_names, mat_root);
    out.base_vertices = std::make_shared<std::vector<Vertex>>(std::move(parsed.mesh.vertices));
    out.scratch_vertices = *out.base_vertices;
    out.anim_cache = std::shared_ptr<VertexAnimCache>(std::move(vac));
    out.dyn_mesh = owned.get();
    out.mesh = out.dyn_mesh;
    owned_dyn_meshes_.push_back(std::move(owned));
    out.last_anim_frame = -1e9f;
    LogInfo("concept: loaded vertex animation cache {} ({} verts, {} frames, start={}, fps={:.2f})",
            vac_rel_path, out.anim_cache->vertex_count, out.anim_cache->frame_count,
            out.anim_cache->start_frame, out.anim_fps);
    return true;
}

bool ConceptLoop::LoadPropManifest(const std::string& manifest_rel_path, PropInstance& out) {
    const std::filesystem::path full = ResolveAssetPath(manifest_rel_path);
    const auto text = ReadTextFile(full);
    if (!text) {
        LogWarn("concept: missing prop manifest {}", pt::os::PathToUtf8(full));
        return false;
    }
    json::Value doc;
    std::string err;
    if (!json::Parse(*text, doc, &err) || !doc.IsObject()) {
        LogWarn("concept: invalid prop manifest {}: {}", manifest_rel_path, err);
        return false;
    }
    const json::Value* materials_json = doc.Find("materials");
    if (materials_json && (!materials_json->IsObject() || materials_json->object.empty())) materials_json = nullptr;
    const MaterialConfig mat_cfg_box{materials_json};
    const MaterialConfig* materials_cfg = materials_json ? &mat_cfg_box : nullptr;
    const std::string native_fmdl = doc.String("native_fmdl");
    const std::string native_package = doc.String("native_package");
    const std::string cache_scope = materials_cfg
        ? manifest_rel_path
        : (!native_fmdl.empty() ? ("native:" + native_fmdl) : std::string{});
    const std::string model_rel = JoinRelPath(manifest_rel_path, doc.String("model"));
    const std::string vac_rel = JoinRelPath(manifest_rel_path, doc.String("vertex_cache"));
    if (!model_rel.empty()) {
        if (!vac_rel.empty()) {
            LoadAnimatedProp(model_rel, vac_rel, out, materials_cfg, cache_scope, native_fmdl, native_package);
        } else if (model_rel.starts_with("/Assets/")) {
            out.mesh = LoadVfsFmdl(model_rel, doc.String("package"));
        } else {
            out.mesh = LoadLocalGlb(model_rel, materials_cfg, cache_scope);
        }
    }
    if (doc.Find("fps")) {
        const float fps = static_cast<float>(doc.Number("fps", out.anim_fps));
        if (fps > 1e-3f) out.anim_fps = fps;
    }
    if (doc.Find("start_frame")) {
        out.anim_start_frame = static_cast<float>(doc.Number("start_frame", out.anim_start_frame));
        out.anim_frame = out.anim_start_frame;
    }
    out.rt_exclude = doc.Bool("rt_exclude", out.rt_exclude);
    if (out.name.find("_dup") != std::string::npos) {
        out.rt_exclude = true;
    }
    if (const json::Value* parts = doc.Find("rigid_parts"); parts && parts->IsArray()) {
        for (size_t i = 0; i < parts->Size(); ++i) {
            const json::Value& pe = *parts->At(i);
            const std::string part_model = JoinRelPath(manifest_rel_path, pe.String("model"));
            if (part_model.empty()) continue;
            RigidPartAnim part;
            part.name = pe.String("name", "part");
            part.mesh = part_model.starts_with("/Assets/") ? LoadVfsFmdl(part_model, pe.String("package"))
                                                          : LoadLocalGlb(part_model, materials_cfg, cache_scope);
            if (!part.mesh) continue;
            part.fps = static_cast<float>(pe.Number("fps", out.anim_fps));
            part.start_frame = static_cast<float>(pe.Number("start_frame", out.anim_start_frame));
            part.source_id = next_source_id_++;
            ReadRigidFrames(pe, part);
            if (part.FrameCount() > out.anim_frame_count) {
                out.anim_frame_count = part.FrameCount();
                if (part.fps > 1e-3f && !out.anim_cache) out.anim_fps = part.fps;
            }
            out.rigid_parts.push_back(std::move(part));
        }
    }
    if (out.anim_frame_count == 0 && doc.Find("frame_count")) {
        out.anim_frame_count = static_cast<uint32_t>(std::max(0.0, doc.Number("frame_count", 0.0)));
    }
    const bool ok = out.mesh != nullptr || !out.rigid_parts.empty();
    if (ok) {
        LogInfo("concept: loaded prop manifest {} (mesh={}, vac={}, rigid_parts={}, frames={}, fps={:.2f})",
                manifest_rel_path, out.mesh != nullptr ? 1 : 0, out.anim_cache != nullptr ? 1 : 0,
                out.rigid_parts.size(), out.anim_frame_count, out.anim_fps);
    }
    return ok;
}

void ConceptLoop::SyncPropAnimMesh(PropInstance& p) {
    if (!p.dyn_mesh || !p.anim_cache || !p.anim_cache->Valid() || !p.base_vertices) return;
    const float df = std::abs(p.anim_frame - p.last_anim_frame);
    if (!p.anim_dirty && df < 1e-4f) {
        if (p.had_vertex_motion && !p.scratch_vertices.empty()) {
            for (Vertex& v : p.scratch_vertices) {
                v.color = glm::vec4(v.position, 0.0f);
            }
            models_.Scene().UpdateMeshVertices(*p.dyn_mesh, p.scratch_vertices.data(), p.scratch_vertices.size());
            p.had_vertex_motion = false;
        }
        return;
    }
    const bool is_dup = (p.name.find("_dup") != std::string::npos);
    const bool continuous = !is_dup && p.had_prev_anim && !p.anim_dirty && df >= 1e-4f && df <= 3.0f &&
                            p.prev_positions.size() == p.base_vertices->size();
    p.anim_cache->SampleFrame(p.anim_frame, p.scratch_vertices, *p.base_vertices);
    if (is_dup) {
        for (Vertex& v : p.scratch_vertices) {
            v.color = glm::vec4(v.position, 0.0f);
        }
        p.had_vertex_motion = false;
    } else {
        if (p.prev_positions.size() != p.scratch_vertices.size()) {
            p.prev_positions.resize(p.scratch_vertices.size());
        }
        if (continuous) {
            for (size_t i = 0; i < p.scratch_vertices.size(); ++i) {
                p.scratch_vertices[i].color = glm::vec4(p.prev_positions[i], 1.0f);
                p.prev_positions[i] = p.scratch_vertices[i].position;
            }
            p.had_vertex_motion = true;
        } else {
            for (size_t i = 0; i < p.scratch_vertices.size(); ++i) {
                p.prev_positions[i] = p.scratch_vertices[i].position;
                p.scratch_vertices[i].color = glm::vec4(p.scratch_vertices[i].position, 0.0f);
            }
            p.had_vertex_motion = false;
        }
    }
    if (models_.Scene().UpdateMeshVertices(*p.dyn_mesh, p.scratch_vertices.data(), p.scratch_vertices.size())) {
        p.last_anim_frame = p.anim_frame;
        p.anim_dirty = false;
        p.had_prev_anim = true;
    }
}

void ConceptLoop::SyncSwarmPoses() {
    std::array<PropInstance*, 16> poses{};
    size_t used = 0;
    for (auto& p : props_) {
        if (!p.visible || !p.IsSwarmCopy()) continue;
        const auto end = poses.begin() + used;
        const auto it = std::find_if(poses.begin(), end, [&](const PropInstance* other) {
            return other->anim_frame == p.anim_frame && other->manifest_path == p.manifest_path;
        });
        if (it != end) {
            p.mesh = (*it)->mesh;
            p.anim_dirty = true;
            continue;
        }
        p.mesh = p.dyn_mesh;
        SyncPropAnimMesh(p);
        if (!p.anim_dirty && used < poses.size()) poses[used++] = &p;
    }
    if (swarm_.Visible()) {
        const Camera camera = camera_override_ ? *camera_override_ : game_.GetCamera();
        swarm_.Pose(models_.Scene(), camera.position, camera.Forward(), game_.GetPlayer().zoom);
    }
}

void ConceptLoop::FlushDeferredMeshes() {
    if (deferred_destroy_meshes_.empty()) return;
    std::vector<GpuMesh*> batch;
    batch.reserve(deferred_destroy_meshes_.size());
    for (auto& m : deferred_destroy_meshes_) {
        if (m) batch.push_back(m.get());
    }
    models_.Scene().DestroyBatch(batch);
    deferred_destroy_meshes_.clear();
}

void ConceptLoop::DestroyOwnedMeshes(bool defer_gpu) {
    for (auto& mesh : swarm_.TakeMeshes()) owned_dyn_meshes_.push_back(std::move(mesh));
    if (!owned_dyn_meshes_.empty()) {
        if (defer_gpu) {
            deferred_destroy_meshes_.reserve(deferred_destroy_meshes_.size() + owned_dyn_meshes_.size());
            for (auto& m : owned_dyn_meshes_) {
                if (m) deferred_destroy_meshes_.push_back(std::move(m));
            }
            owned_dyn_meshes_.clear();
        } else {
            std::vector<GpuMesh*> batch;
            batch.reserve(owned_dyn_meshes_.size());
            for (auto& m : owned_dyn_meshes_) {
                if (m) batch.push_back(m.get());
            }
            models_.Scene().DestroyBatch(batch);
            owned_dyn_meshes_.clear();
        }
    }
    for (auto& p : props_) {
        if (p.dyn_mesh) {
            p.dyn_mesh = nullptr;
            p.mesh = nullptr;
        }
    }
    struct CpuGarbage {
        std::unordered_map<std::string, PropInstance> preloaded;
        CachedSection main_sec;
        CachedSection end_sec;
        std::vector<std::shared_ptr<VertexAnimCache>> anim_caches;
        std::vector<std::shared_ptr<std::vector<Vertex>>> base_verts;
    };
    auto garbage = std::make_shared<CpuGarbage>();
    garbage->preloaded = std::move(preloaded_props_);
    garbage->main_sec = std::move(main_section_);
    garbage->end_sec = std::move(end_section_);
    garbage->anim_caches.reserve(props_.size());
    garbage->base_verts.reserve(props_.size());
    for (auto& p : props_) {
        if (p.anim_cache) garbage->anim_caches.push_back(std::move(p.anim_cache));
        if (p.base_vertices) garbage->base_verts.push_back(std::move(p.base_vertices));
    }
    preloaded_props_.clear();
    main_section_ = CachedSection{};
    end_section_ = CachedSection{};
    std::thread([garbage = std::move(garbage)]() mutable { garbage.reset(); }).detach();
}

bool ConceptLoop::LoadCollisionGlb(const std::string& rel_path, bool clip_open_set) {
    const std::filesystem::path full = content_dir_ / pt::os::PathFromUtf8(rel_path);
    const auto bytes = ReadModelFile(full);
    if (!bytes) {
        LogWarn("concept: missing collision model {}", pt::os::PathToUtf8(full));
        return false;
    }
    FmdlModel parsed;
    std::string error;
    if (!LoadGltfModel(*bytes, "/Assets/concept/" + rel_path, nullptr, parsed, &error)) {
        LogWarn("concept: collision glb error: {}", error);
        return false;
    }
    if (!clip_open_set) {
        collision_.Clear();
        surfaces_.clear();
        col_owners_.clear();
    }
    std::vector<GeomTriangle> tris;
    const auto& verts = parsed.mesh.vertices;
    const auto& inds = parsed.mesh.indices;
    tris.reserve(inds.size() / 3 + 4);
    for (size_t i = 0; i + 2 < inds.size(); i += 3) {
        const glm::vec3 a = verts[inds[i]].position;
        const glm::vec3 b = verts[inds[i + 1]].position;
        const glm::vec3 c = verts[inds[i + 2]].position;
        if (clip_open_set) {
            const float max_x = std::max({a.x, b.x, c.x});
            const float min_z = std::min({a.z, b.z, c.z});
            const float max_z = std::max({a.z, b.z, c.z});
            if (max_x > kOpenSetXClipMin && max_z <= kOpenSetZSplit) {
                continue;
            }
            if (max_x > kOpenSetXClipMin && min_z < kOpenSetZSplit) {
                const size_t before = tris.size();
                ClipGeomTriZMin(a, b, c, kOpenSetZSplit, tris);
                for (size_t k = before; k < tris.size(); ++k) {
                    SurfaceTriangle st{tris[k].a, tris[k].b, tris[k].c,
                                       (tris[k].a.x < -14.5f && tris[k].b.x < -14.5f) ? 0x5F263606u : 0u};
                    surfaces_.push_back(st);
                }
                continue;
            }
        }
        GeomTriangle gt;
        gt.a = a;
        gt.b = b;
        gt.c = c;
        gt.node = 0;
        gt.shape_flags = 0x200;
        gt.tags = 0x700;
        tris.push_back(gt);
        SurfaceTriangle st;
        st.a = a;
        st.b = b;
        st.c = c;
        st.material = (a.x < -14.5f && b.x < -14.5f) ? 0x5F263606u : 0u;
        surfaces_.push_back(st);
    }
    if (clip_open_set) {
        auto push_tri = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 p2) {
            GeomTriangle gt;
            gt.a = p0;
            gt.b = p1;
            gt.c = p2;
            gt.node = 0;
            gt.shape_flags = 0x200;
            gt.tags = 0x700;
            tris.push_back(gt);
        };
        const glm::vec3 q0{-1.60f, 0.0f, 15.30f}, q1{-0.9714f, 0.0f, 15.50f};
        const glm::vec3 q2{-0.9714f, 3.40f, 15.50f}, q3{-1.60f, 3.40f, 15.30f};
        push_tri(q0, q1, q2);
        push_tri(q0, q2, q3);
        push_tri(q0, q2, q1);
        push_tri(q0, q3, q2);
    }
    const uint32_t owner = collision_.AddOwner("concept_map");
    col_owners_["concept_map"] = owner;
    collision_.AddTriangles(tris, glm::mat4(1.0f), -1, owner);
    collision_.Build();
    LogInfo("concept: loaded collision hull ({} triangles, clip_open_set={})", tris.size(), clip_open_set ? 1 : 0);
    return true;
}

bool ConceptLoop::LoadSceneJson(bool reuse_open_toy) {
    const auto text = ReadTextFile(content_dir_ / "scene.json");
    if (!text) {
        LogWarn("concept: cannot read scene.json in {}", pt::os::PathToUtf8(content_dir_));
        return false;
    }
    json::Value doc;
    std::string err;
    if (!json::Parse(*text, doc, &err) || !doc.IsObject()) {
        LogWarn("concept: invalid scene.json: {}", err);
        return false;
    }
    if (const json::Value* sp = doc.Find("spawn"); sp && sp->IsObject()) {
        spawn_pos_ = ReadVec3(sp->Find("position"), spawn_pos_);
        spawn_yaw_deg_ = static_cast<float>(sp->Number("yaw_deg", 180.0));
        spawn_pitch_deg_ = static_cast<float>(sp->Number("pitch_deg", -2.0));
    }

    uint64_t next_lid = 0xC0CE1000ull + lights_.size();
    if (!reuse_open_toy) {
        statics_.clear();
        props_.clear();
        prop_by_name_.clear();
        lights_.clear();
        light_by_name_.clear();
        collision_.Clear();
        surfaces_.clear();
        col_owners_.clear();
        open_set_loaded_ = false;
        set_1e_loaded_ = false;
        toy_set_loaded_ = false;
        toy_edge_.reset();
        school_threshold_.reset();
        next_lid = 0xC0CE1000ull;

        open_set_loaded_ = LoadOpenSet(kOpenSetGlbPath, kOpenSetLightsPath, next_lid);
        set_1e_loaded_ = LoadSet1E(kSet1EGlbPath, next_lid);
        swarm_decals_loaded_ = LoadSwarmDecals(kSwarmDecalsGlbPath);
        LoadSwarm();
        toy_set_loaded_ = LoadToySet(kToySetGlbPath, kToySetLightsPath, next_lid);
    }

    if (open_set_loaded_ && toy_set_loaded_) {
        collision_.Build();
    } else {
        const std::string col_path = doc.String("collision", "models/collision.glb");
        if (!LoadCollisionGlb(col_path, open_set_loaded_)) {
            if (!open_set_loaded_) return false;
            collision_.Build();
        }
    }

    if (const json::Value* arr = doc.Find("static_models")) {
        for (size_t i = 0; i < arr->Size(); ++i) {
            const json::Value& e = *arr->At(i);
            PropInstance p;
            p.name = e.String("name", "static");
            const std::string model_path = e.String("model");
            const bool is_legacy_hall = (p.name == "hallway_static" || model_path == "models/hallway_static.glb");
            if (is_legacy_hall && open_set_loaded_ && toy_set_loaded_) {
                continue;
            }
            const bool clip_seg1 = open_set_loaded_ && is_legacy_hall;
            if (model_path.starts_with("/Assets/")) {
                p.mesh = LoadVfsFmdl(model_path, e.String("package"));
            } else {
                p.mesh = LoadLocalGlb(model_path, nullptr, {}, clip_seg1);
            }
            p.pos = ReadVec3(e.Find("position"), glm::vec3(0.0f));
            p.rot_deg = ReadVec3(e.Find("rotation"), glm::vec3(0.0f));
            p.scale = ReadVec3(e.Find("scale"), glm::vec3(1.0f));
            p.visible = true;
            p.source_id = next_source_id_++;
            if (p.mesh) statics_.push_back(std::move(p));
        }
    }

    static const std::unordered_set<std::string> kLegacySeg234Props = {
        "toy_robot", "purple_mist", "kneeling_figure", "shadow_mass",
        "basement_door", "exhaust_fan_0", "exhaust_fan_1", "exhaust_fan_2",
    };
    if (const json::Value* arr = doc.Find("props")) {
        for (size_t i = 0; i < arr->Size(); ++i) {
            const json::Value& e = *arr->At(i);
            const std::string pname = e.String("name", "prop");
            if ((open_set_loaded_ || toy_set_loaded_) && prop_by_name_.contains(pname)) {
                continue;
            }
            if (toy_set_loaded_ && kLegacySeg234Props.contains(pname)) {
                continue;
            }
            PropInstance p;
            p.name = pname;
            const std::string manifest_path = e.String("manifest");
            const std::string model_path = e.String("model");
            const std::string vac_path = e.String("vertex_cache");
            if (!manifest_path.empty()) {
                LoadPropManifest(manifest_path, p);
            } else if (!vac_path.empty()) {
                LoadAnimatedProp(model_path, vac_path, p);
            } else if (model_path.starts_with("/Assets/")) {
                p.mesh = LoadVfsFmdl(model_path, e.String("package"));
            } else {
                p.mesh = LoadLocalGlb(model_path, nullptr, {}, false, &p.sub_mat_names);
            }
            p.pos = ReadVec3(e.Find("position"), glm::vec3(0.0f));
            p.rot_deg = ReadVec3(e.Find("rotation"), glm::vec3(0.0f));
            p.scale = ReadVec3(e.Find("scale"), glm::vec3(1.0f));
            p.visible = e.Bool("visible", true);
            p.source_id = next_source_id_++;
            if (p.mesh || !p.rigid_parts.empty()) {
                prop_by_name_[p.name] = props_.size();
                props_.push_back(std::move(p));
            }
        }
    }

    static const std::unordered_set<std::string> kLegacySeg1WindowLights = {
        "L_window_sky", "L_window_reveal", "L_sill_bounce", "L_window_sun", "L_left_wall_sun",
        "L_window_bounce", "L_right_near_fill", "L_floor_sheen", "L_right_wall_fill",
    };
    static const std::unordered_set<std::string> kLegacySeg234Lights = {
        "L_toy_robot", "L_toy_cyan", "L_toy_orange", "L_kneeling_rim",
        "L_1g_toy_purple", "L_1g_toy_green",
        "L_seg3_bulb1", "L_seg3_bulb2", "L_exhaust_fans", "L_exhaust_fan_L", "L_exhaust_fan_R",
        "L_stairs_bulb", "L_stairs_mid",
    };
    if (const json::Value* arr = doc.Find("lights")) {
        for (size_t i = 0; i < arr->Size(); ++i) {
            const json::Value& e = *arr->At(i);
            const std::string lname = e.String("name", "light");
            if (open_set_loaded_ && (kLegacySeg1WindowLights.contains(lname) || light_by_name_.contains(lname))) {
                continue;
            }
            if (toy_set_loaded_ && (kLegacySeg234Lights.contains(lname) || light_by_name_.contains(lname))) {
                continue;
            }
            LightInstance l;
            l.name = lname;
            l.type = e.String("type", "point") == "spot" ? LightType::Spot : LightType::Point;
            l.pos = ReadVec3(e.Find("position"), glm::vec3(0.0f));
            l.dir = glm::normalize(ReadVec3(e.Find("direction"), glm::vec3(0.0f, -1.0f, 0.0f)));
            l.color = ReadVec3(e.Find("color"), glm::vec3(1.0f));
            l.intensity = static_cast<float>(e.Number("intensity", 10.0));
            l.outer_range = static_cast<float>(e.Number("outer_range", 8.0));
            l.umbra_deg = static_cast<float>(e.Number("umbra", 40.0));
            l.penumbra_deg = static_cast<float>(e.Number("penumbra", 70.0));
            l.cast_shadow = e.Bool("cast_shadow", false);
            l.enabled = e.Bool("enabled", true);
            if (open_set_loaded_ && lname == "L_seg1_ambient") {
                l.enabled = false;
                l.lumen = 0.0f;
            }
            if (e.Find("lumen")) {
                l.photometric = true;
                l.lumen = (open_set_loaded_ && lname == "L_seg1_ambient") ? 0.0f : static_cast<float>(e.Number("lumen", 0.0));
                l.temperature = static_cast<float>(e.Number("temperature", 6500.0));
                l.inner_range = static_cast<float>(e.Number("inner_range", 0.2));
                l.exponent = static_cast<float>(e.Number("exponent", 1.0));
                l.light_size = static_cast<float>(e.Number("light_size", 0.1));
            }
            l.id = next_lid++;
            light_by_name_[l.name] = lights_.size();
            lights_.push_back(std::move(l));
        }
    }
    markers_.clear();
    if (const json::Value* markers = doc.Find("markers"); markers && markers->IsObject()) {
        for (const auto& [name, value] : markers->object) {
            markers_[name] = ReadVec3(&value, glm::vec3(0.0f));
        }
    }
    lighting_row_ = -1;
    if (const json::Value* look = doc.Find("look"); look && look->IsObject()) {
        lighting_row_ = static_cast<int>(look->Number("lighting_row", -1.0));
        ambient_sh_ = ReadVec3(look->Find("ambient"), ambient_sh_);
        if (const json::Value* box = look->Find("ambient_box"); box && box->IsObject()) {
            ambient_center_ = ReadVec3(box->Find("center"), ambient_center_);
            ambient_size_ = ReadVec3(box->Find("size"), ambient_size_);
        }
        if (const json::Value* grade = look->Find("grade"); grade && grade->IsObject()) {
            color_scale_ = ReadVec3(grade->Find("color_scale"), color_scale_);
            black_lift_ = ReadVec3(grade->Find("black_lift"), black_lift_);
            start_slope_ = static_cast<float>(grade->Number("start_slope", start_slope_));
            end_slope_ = static_cast<float>(grade->Number("end_slope", end_slope_));
            grain_strength_ = static_cast<float>(grade->Number("grain", grain_strength_));
            exposure_ev_ = static_cast<float>(grade->Number("exposure_ev", exposure_ev_));
        }
        if (const json::Value* haze = look->Find("haze"); haze && haze->IsObject()) {
            fog_density_ = static_cast<float>(haze->Number("density", fog_density_));
            fog_color_ = ReadVec3(haze->Find("color"), fog_color_);
            fog_near_ = static_cast<float>(haze->Number("near", fog_near_));
            fog_far_ = static_cast<float>(haze->Number("far", fog_far_));
            fog_falloff_ = static_cast<float>(haze->Number("falloff", fog_falloff_));
        }
        bloom_override_ = false;
        if (const json::Value* bloom = look->Find("bloom"); bloom && bloom->IsObject()) {
            bloom_override_ = true;
            bloom_weight_ = static_cast<float>(bloom->Number("weight", bloom_weight_));
            bloom_extraction_ = static_cast<float>(bloom->Number("extraction", bloom_extraction_));
            bloom_size_ = static_cast<float>(bloom->Number("size", bloom_size_));
        }
        video_softness_ = false;
        screen_distortion_ = false;
        if (const json::Value* soft = look->Find("softness"); soft && soft->IsObject()) {
            video_softness_ = soft->Bool("enabled", true);
            blur_fetch_band_ = static_cast<float>(soft->Number("blur_fetch_band", blur_fetch_band_));
            blur_blend_rate_ = static_cast<float>(soft->Number("blur_blend_rate", blur_blend_rate_));
            screen_distortion_ = soft->Bool("distortion", false);
        }
    }
    for (const char* pname : {
             "fig1c_child", "fig1c_adult",
             "fig1c_centipede_01", "fig1c_centipede_02", "fig1c_centipede_03",
             "fig1c_centipede_04", "fig1c_centipede_05", "fig1c_centipede_06",
             "child_kneel", "slug",
             "hsh_loom", "hsh_hand_reach", "hsh_dive", "hsh_crawl_chase", "hsh_crawl_loop", "hsh_bound", "hsh_grab"}) {
        if (prop_by_name_.contains(pname)) continue;
        if (auto pit = preloaded_props_.find(pname); pit != preloaded_props_.end()) {
            PropInstance p = pit->second;
            p.visible = false;
            p.had_prev_anim = false;
            p.had_vertex_motion = false;
            p.anim_dirty = true;
            p.last_anim_frame = -1e9f;
            p.source_id = next_source_id_++;
            prop_by_name_[p.name] = props_.size();
            props_.push_back(std::move(p));
        }
    }

    main_section_.ready = !statics_.empty();
    main_section_.key = "main";
    main_section_.statics = statics_;
    main_section_.props = props_;
    main_section_.prop_by_name = prop_by_name_;
    main_section_.lights = lights_;
    main_section_.light_by_name = light_by_name_;
    main_section_.surfaces = surfaces_;
    main_section_.col_owners = col_owners_;
    main_section_.lighting_row = lighting_row_;
    main_section_.ambient_center = ambient_center_;
    main_section_.ambient_size = ambient_size_;

    LogInfo("concept: loaded scene ({} static, {} props, {} lights, lighting row {})", statics_.size(), props_.size(), lights_.size(),
            lighting_row_);
    return !statics_.empty();
}

bool ConceptLoop::LoadLuaScript() {
    const std::filesystem::path script_path = FindLuaScriptPath(content_dir_);
    if (script_path.empty()) {
        LogWarn("concept: loop_concept.lua not found");
        return false;
    }
    const auto text = ReadTextFile(script_path);
    if (!text) {
        LogWarn("concept: failed to read {}", pt::os::PathToUtf8(script_path));
        return false;
    }
    std::vector<uint8_t> bytes(text->begin(), text->end());
    if (!game_.Scripts().Vm().RunChunk(pt::os::PathToUtf8(script_path), bytes)) {
        LogWarn("concept: failed to execute loop_concept.lua");
        return false;
    }
    int first = 0;
    if (game_.Scripts().Vm().CallTableFunction("ConceptLoop", "OnEnter", 0, 0, nullptr, &first)) {
        LogInfo("concept: loop_concept.lua OnEnter initialized");
    }
    return true;
}

bool ConceptLoop::Start(bool from_ng3_door) {
    if (!Available()) {
        LogWarn("concept: content not installed in {}", pt::os::PathToUtf8(content_dir_));
        return false;
    }
    if (active_) {
        Stop();
    }
    FlushDeferredMeshes();
    from_ng3_door_ = from_ng3_door;
    finished_ = false;
    elapsed_ = 0.0f;
    camera_override_.reset();
    overlay_ = TitleOverlay{};

    if (main_section_.ready) {
        statics_ = main_section_.statics;
        props_ = main_section_.props;
        prop_by_name_ = main_section_.prop_by_name;
        lights_ = main_section_.lights;
        light_by_name_ = main_section_.light_by_name;
        surfaces_ = main_section_.surfaces;
        col_owners_ = main_section_.col_owners;
        lighting_row_ = main_section_.lighting_row;
        ambient_center_ = main_section_.ambient_center;
        ambient_size_ = main_section_.ambient_size;
        end_set_active_ = false;
        for (auto& [cname, cid] : col_owners_) {
            collision_.SetOwnerActive(cid, true);
        }
    } else {
        LoadConceptNatives(vfs_);
        if (!LoadSceneJson()) {
            return false;
        }
        ParseFig1cTablesFromDisk();
    }

    if (title_atlas_tex_ == 0) {
        const auto atlas_path = ResolveAssetPath("textures/title_silent_hills_glyphs.png");
        if (std::filesystem::exists(atlas_path)) {
            title_atlas_tex_ = models_.Textures().LoadImageFile(atlas_path, "concept:title_silent_hills_glyphs");
        }
    }

    Player& p = game_.GetPlayer();
    p.locks = PadLocks{};
    p.spawned = true;
    p.controller.Reset();
    p.Warp(spawn_pos_, glm::radians(spawn_yaw_deg_ - 180.0f));
    p.pitch = p.target_pitch = glm::radians(spawn_pitch_deg_);
    p.handy_light.enable = false;

    active_ = true;
    if (!LoadLuaScript()) {
        active_ = false;
        return false;
    }
    if (!end_section_.ready && !preload_) {
        BeginEndSetAsyncPreload();
    }
    game_.Effects().CallFadeIn(0.8f);
    LogInfo("concept: started Concept Movie loop (from_ng3_door={}) [preloaded={}]", from_ng3_door ? 1 : 0, main_section_.ready ? 1 : 0);
    return true;
}

void ConceptLoop::StopAllAudio() {
    if (GameAudio* audio = game_.Audio()) {
        for (uint32_t id : active_playing_ids_) {
            audio->StopPlayingId(id, 0.25f);
        }
    }
    active_playing_ids_.clear();
    ambience_gain_.clear();
}

void ConceptLoop::Stop() {
    if (!active_) return;
    const auto stop_t0 = std::chrono::steady_clock::now();
    if (lisa_jumpscare_active_ || game_.Demos().IsPlaying("gc_p07_030")) {
        game_.Demos().Skip("gc_p07_030");
    }
    lisa_jumpscare_active_ = false;
    int first = 0;
    game_.Scripts().Vm().CallTableFunction("ConceptLoop", "OnExit", 0, 0, nullptr, &first);
    SetToyPower(1.0f);
    StopAllAudio();
    chase_running_ = false;
    CancelAsyncPreload();
    active_ = false;
    finished_ = false;
    vol_smoke_density_ = 0.0f;
    ClearPuffs();
    camera_override_.reset();
    overlay_ = TitleOverlay{};
    DestroyOwnedMeshes(true);
    struct StopCpuGarbage {
        std::vector<PropInstance> statics;
        std::vector<PropInstance> props;
        std::unordered_map<std::string, size_t> prop_by_name;
        std::vector<LightInstance> lights;
        std::unordered_map<std::string, size_t> light_by_name;
        CollisionWorld collision;
        CollisionWorld end_collision;
        std::vector<SurfaceTriangle> surfaces;
        std::unordered_map<std::string, uint32_t> col_owners;
    };
    auto stop_garbage = std::make_shared<StopCpuGarbage>();
    stop_garbage->statics = std::move(statics_);
    stop_garbage->props = std::move(props_);
    stop_garbage->prop_by_name = std::move(prop_by_name_);
    stop_garbage->lights = std::move(lights_);
    stop_garbage->light_by_name = std::move(light_by_name_);
    stop_garbage->collision = std::move(collision_);
    stop_garbage->end_collision = std::move(end_collision_);
    stop_garbage->surfaces = std::move(surfaces_);
    stop_garbage->col_owners = std::move(col_owners_);
    statics_.clear();
    props_.clear();
    prop_by_name_.clear();
    lights_.clear();
    light_by_name_.clear();
    collision_ = CollisionWorld{};
    end_collision_ = CollisionWorld{};
    surfaces_.clear();
    col_owners_.clear();
    std::thread([stop_garbage = std::move(stop_garbage)]() mutable { stop_garbage.reset(); }).detach();
    open_set_loaded_ = false;
    toy_set_loaded_ = false;
    end_set_active_ = false;
    debug_f8_prev_ = false;
    debug_chase_caught_pending_ = false;
    big_zoom_ = false;
    big_zoom_target_ = 2.0f;
    lean_zoom_ = 0.0f;
    const double stop_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - stop_t0).count();
    LogInfo("concept: stopped Concept Movie loop ({:.2f} ms)", stop_ms);
}

void ConceptLoop::Update(float dt, const InputState& input) {
    if (!active_) return;
    elapsed_ += dt;

    if (preload_ && !end_section_.ready && !end_set_active_) {
        StepAsyncPreload(4.0);
    }

    if (SDL_WasInit(SDL_INIT_VIDEO)) {
        int num_keys = 0;
        const bool* keys = SDL_GetKeyboardState(&num_keys);
        const bool f8_down = (keys && SDL_SCANCODE_F8 < num_keys && keys[SDL_SCANCODE_F8]);
        if (f8_down && !debug_f8_prev_) {
            debug_chase_caught_pending_ = true;
        }
        debug_f8_prev_ = f8_down;
    }

    if (shake_remaining_ > 0.0f) {
        shake_remaining_ = std::max(0.0f, shake_remaining_ - dt);
        shake_phase_ += dt * 42.0f;
        const float env = shake_intensity_ * std::min(1.0f, shake_remaining_ * 4.0f);
        shake_offset_ = glm::vec3(std::sin(shake_phase_ * 1.3f), std::cos(shake_phase_ * 1.7f), 0.0f) * (env * 0.035f);
        shake_roll_ = std::sin(shake_phase_ * 0.9f) * env * 0.045f;
    } else {
        shake_offset_ = glm::vec3(0.0f);
        shake_roll_ = 0.0f;
        shake_intensity_ = 0.0f;
    }

    tremble_ += (tremble_target_ - tremble_) * std::min(1.0f, dt * 6.0f);
    tremble_target_ = 0.0f;
    if (tremble_ > 1e-4f) {
        tremble_phase_ += dt;
        const float t = tremble_phase_ * 6.2831853f;
        const float a = tremble_ * 0.0064f;
        tremble_yaw_ = a * (0.55f * std::sin(t * 2.3f) + 0.30f * std::sin(t * 5.9f + 1.1f) + 0.15f * std::sin(t * 11.3f + 2.3f));
        tremble_pitch_ = a * (0.55f * std::sin(t * 2.9f + 0.7f) + 0.30f * std::sin(t * 6.7f + 2.9f) + 0.15f * std::sin(t * 12.1f + 0.4f));
    } else {
        tremble_yaw_ = 0.0f;
        tremble_pitch_ = 0.0f;
    }

    if (!camera_override_ && !game_.Demos().ControlsPlayer()) {
        PlayerFrameContext ctx;
        ctx.big_zoom = big_zoom_;
        ctx.big_zoom_target = big_zoom_target_;
        ctx.lean_zoom = lean_zoom_;
        ctx.invert_x = game_.Options().invert_x;
        ctx.invert_y = game_.Options().invert_y;
        auto& player = game_.GetPlayer();
        const glm::vec3 feet = player.Feet();
        const float reach = player.controller.shape.radius + 0.025f;
        const bool at_door = !end_set_active_ && school_threshold_ && collision_.OwnerActive(*school_threshold_) &&
                             feet.z >= kSchoolThresholdZ - reach && feet.z < kSchoolThresholdZ;
        const bool at_toys = !end_set_active_ && toy_edge_ && feet.z >= toy_edge_->min_z && feet.z <= toy_edge_->max_z &&
                             feet.x <= toy_edge_->plane_x + reach;
        if (at_door || at_toys) {
            InputState motion = input;
            const glm::vec3 f = player.CameraForward();
            const glm::vec2 into = at_door ? glm::vec2(f.x, f.z) : glm::vec2(f.z, -f.x);
            motion.left_stick -= into * std::max(0.0f, glm::dot(input.left_stick, into));
            player.Update(dt, motion, Collision(), ctx);
        } else {
            player.Update(dt, input, Collision(), ctx);
        }
    }

    if (lisa_jumpscare_active_ && !game_.Demos().IsPlaying("gc_p07_030")) {
        lisa_jumpscare_active_ = false;
        LogInfo("END_EVENT:lisa_jumpscare_finished");
    }

    chase_running_ = false;
    int first = 0;
    game_.Scripts().Vm().CallTableFunction(
        "ConceptLoop", "Update", 1, 0,
        [dt](lua_State* L) { lua_pushnumber(L, dt); }, &first);

    for (auto& p : props_) {
        if (p.anim_playing && p.anim_frame_count > 1) {
            const float span = static_cast<float>(p.anim_frame_count - 1);
            float local = (p.anim_frame - p.anim_start_frame) + dt * p.anim_fps * p.anim_speed;
            if (p.anim_loop) {
                local = std::fmod(local, span);
                if (local < 0.0f) local += span;
            } else {
                if (local >= span) {
                    local = span;
                    p.anim_playing = false;
                } else if (local <= 0.0f) {
                    local = 0.0f;
                    p.anim_playing = false;
                }
            }
            p.anim_frame = p.anim_start_frame + local;
            if (p.anim_cache) {
                if (p.visible) {
                    if (!p.IsSwarmCopy()) SyncPropAnimMesh(p);
                } else {
                    p.anim_dirty = true;
                }
            }
        }
    }

    SyncSwarmPoses();
}

void ConceptLoop::CollectDraws(std::vector<DrawItem>& out) const {
    if (!active_) return;
    auto emit = [&](const PropInstance& p) {
        if (!p.visible) return;
        const glm::mat4 world = p.use_matrix ? p.custom_matrix : ComposeTransform(p.pos, p.rot_deg, p.scale);
        if (p.mesh) {
            DrawItem item;
            item.mesh = p.mesh;
            item.transform = world;
            item.tint = p.tint;
            item.source = p.source_id;
            item.rt_exclude = p.rt_exclude;
            out.push_back(item);
        }
        for (const auto& part : p.rigid_parts) {
            if (!part.mesh) continue;
            DrawItem item;
            item.mesh = part.mesh;
            item.transform = world * part.SampleTransform(p.anim_frame);
            item.tint = p.tint;
            item.source = part.source_id;
            item.rt_exclude = p.rt_exclude;
            out.push_back(item);
        }
    };
    for (const auto& s : statics_) emit(s);
    for (const auto& p : props_) emit(p);
    if (!end_set_active_) swarm_.CollectDraws(out);
}

SceneLight ConceptLoop::PhotometricLight(const LightInstance& l) const {
    constexpr float kPi = 3.14159265358979f;
    const auto cos_half = [](float degrees) { return std::cos(degrees * kPi / 360.0f); };
    SceneLight sl;
    sl.id = l.id;
    sl.name = l.name;
    sl.type = l.type;
    sl.position = l.pos;
    sl.direction = glm::normalize(l.dir);
    sl.up = std::abs(sl.direction.y) > 0.95f ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
    const glm::vec3 rgb = light_math::ColorFromTemperature(l.temperature, 0.0f, l.lumen, l.color);
    sl.inner_range = l.inner_range;
    sl.outer_range = std::max(l.outer_range, 0.01f);
    sl.source_radius = light_math::SourceRadius(l.light_size);
    sl.dimmer = 0.0f;
    sl.cast_shadow = l.cast_shadow;
    sl.priority = 0xC0;
    sl.shadow_strength = 1.0f;
    sl.specular_scale = l.specular_scale;
    sl.diffuse_scale = l.diffuse_scale;
    sl.shadow_bias = -0.002f;
    sl.view_bias = -0.005f;
    if (l.type == LightType::Spot) {
        const float omega = light_math::SpotSolidAngle(l.umbra_deg, l.penumbra_deg, l.exponent);
        sl.intensity = rgb / omega / kPi;
        sl.cos_outer = cos_half(l.umbra_deg);
        sl.inv_cone_range = 1.0f / std::max(cos_half(l.penumbra_deg) - sl.cos_outer, 1.0e-5f);
        sl.cone_exponent = l.exponent;
        sl.shadow_cos_outer = sl.cos_outer;
        sl.shadow_inv_cone_range = sl.inv_cone_range;
        sl.shadow_fov = std::min(l.umbra_deg, 160.0f) * kPi / 180.0f;
    } else {
        sl.intensity = rgb / (4.0f * kPi) / kPi;
    }
    return sl;
}

void ConceptLoop::ApplyLighting(SceneLighting& out) const {
    if (!active_) return;
    out.lights.clear();
    out.probes.clear();
    out.mirrors.clear();
    out.occluders.clear();

    for (const auto& l : lights_) {
        if (!l.enabled || (l.photometric ? l.lumen <= 1e-4f : l.intensity <= 1e-4f)) continue;
        if (l.photometric) {
            out.lights.push_back(PhotometricLight(l));
            continue;
        }
        SceneLight sl;
        sl.id = l.id;
        sl.name = l.name;
        sl.type = l.type;
        sl.position = l.pos;
        sl.direction = glm::normalize(l.dir);
        sl.up = std::abs(sl.direction.y) > 0.95f ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
        sl.intensity = l.color * l.intensity;
        sl.outer_range = l.outer_range;
        sl.inner_range = l.outer_range * 0.12f;
        sl.source_radius = 0.06f;
        sl.specular_scale = l.specular_scale;
        sl.diffuse_scale = l.diffuse_scale;
        sl.dimmer = 0.0f;
        sl.cast_shadow = l.cast_shadow;
        sl.shadow_bias = -0.002f;
        sl.view_bias = -0.005f;
        sl.shadow_strength = 1.0f;
        sl.priority = l.cast_shadow ? 0x40 : 0x80;
        if (l.type == LightType::Spot) {
            const float cos_in = std::cos(glm::radians(l.umbra_deg * 0.5f));
            const float cos_out = std::cos(glm::radians(l.penumbra_deg * 0.5f));
            sl.cos_outer = cos_out;
            sl.inv_cone_range = 1.0f / std::max(cos_in - cos_out, 1e-4f);
            sl.cone_exponent = 1.5f;
            sl.shadow_cos_outer = cos_out;
            sl.shadow_inv_cone_range = sl.inv_cone_range;
            sl.shadow_fov = glm::radians(std::min(150.0f, l.penumbra_deg + 8.0f));
        }
        out.lights.push_back(sl);
    }

    SceneProbe probe;
    probe.name = "concept_ambient_probe";
    probe.box_world = glm::translate(glm::mat4(1.0f), ambient_center_) * glm::scale(glm::mat4(1.0f), ambient_size_);
    probe.world_to_box = glm::inverse(probe.box_world);
    probe.weight = 1.0f;
    probe.priority = 1;
    probe.sh[0] = ambient_sh_;
    probe.sh[1] = ambient_sh_ * 0.25f;
    out.probes.push_back(probe);

    const float b = std::clamp(look_blend_, 0.0f, 1.0f);
    out.exposure.add_comp[0] = 0.0f;
    out.exposure.add_comp[1] = 0.0f;
    out.exposure.add_comp[2] = 0.0f;
    out.exposure.min_ev = -2.2f;
    out.exposure.max_ev = 1.8f;
    out.exposure.compensation = pinned_exposure_ ? 0.0f : exposure_ev_;
    out.exposure.key = 0.18f;
    out.exposure.speed = 3.5f;
    out.exposure.bloom_weight = 0.25f;
    out.exposure.bloom_extraction = 2.6f;
    out.exposure.bloom_size = 1.5f;
    out.exposure.pinned = pinned_exposure_;
    out.exposure.pinned_ev = exposure_ev_;
    static const LightingRow kOwnRow;
    const LightingRow* row = lighting_row_ >= 0 ? game_.Parameters().Lighting(lighting_row_) : nullptr;
    if (!row && lighting_row_ >= 0 && !game_.Parameters().loaded) row = &kOwnRow;
    if (row) {
        out.exposure.min_ev = row->min_exposure;
        out.exposure.max_ev = row->max_exposure;
        out.exposure.compensation = row->exposure_compensation + (pinned_exposure_ ? 0.0f : exposure_ev_);
        out.exposure.key = row->key_value;
        for (int i = 0; i < 3; ++i) {
            out.exposure.add_comp[i] = row->add_exp_comp[i];
            out.exposure.add_comp_ev[i] = row->add_exp_comp_ev[i];
        }
        out.exposure.bloom_weight = row->bloom_weight;
        out.exposure.bloom_extraction = row->bloom_brightness_extraction;
        out.exposure.bloom_size = row->bloom_size;
    }
    if (!pinned_exposure_) {
        out.exposure.min_ev = std::max(out.exposure.min_ev, -5.4f);
        out.exposure.max_ev = std::min(out.exposure.max_ev, -2.3f);
        out.exposure.speed = 1.4f;
    }
    if (bloom_override_) {
        out.exposure.bloom_weight = bloom_weight_;
        out.exposure.bloom_extraction = bloom_extraction_;
        out.exposure.bloom_size = bloom_size_;
    }
    if (lisa_jumpscare_active_) {
        out.exposure.pinned = true;
        out.exposure.pinned_ev = -4.25f;
        out.exposure.bloom_weight = 0.22f;
        out.exposure.bloom_extraction = 2.20f;
        out.exposure.bloom_size = 1.10f;
    }

    out.screen.lut_path.clear();
    out.screen.previous_lut_path.clear();
    out.screen.lut_blend = 1.0f;
    const glm::vec3 blended_scale = glm::mix(glm::vec3(1.0f), color_scale_, b);
    const bool use_gpu_grade = filmic_grade_active_ && b > 0.001f;
    if (use_gpu_grade) {
        out.screen.color_scale = glm::vec3(1.0f);
        out.screen.black_lift = glm::vec3(0.0f);
        out.screen.start_slope = 1.0f;
        out.screen.end_slope = 1.0f;
    } else {
        out.screen.color_scale = blended_scale;
        out.screen.black_lift = black_lift_ * b;
        out.screen.start_slope = glm::mix(0.40f, start_slope_, b);
        out.screen.end_slope = glm::mix(0.60f, end_slope_, b);
    }
    out.screen.film_grain = grain_strength_ > 0.001f;
    out.screen.grain_strength = grain_strength_;
    out.screen.screen_distortion = screen_distortion_;
    out.screen.full_screen_blur = video_softness_;
    out.screen.blur_fetch_band = blur_fetch_band_;
    out.screen.blur_blend_rate = blur_blend_rate_;
    out.screen.depth_of_field = dof_enabled_;
    out.screen.focus_distance = dof_focus_dist_;
    out.screen.aperture = dof_aperture_;
    out.screen.focal_length = dof_focal_length_;
    out.screen.dof_flags = dof_flags_;
    out.screen.dof_near_limit = dof_near_limit_;
    out.screen.motion_blur = shutter_speed_ >= 0.001f;
    out.screen.shutter_speed = shutter_speed_;
    out.screen.subsurface_scatter = true;
    out.screen.local_reflections = true;
    out.screen.wide_shadow_limit = true;
    out.screen.concept_mode = true;
    out.screen.concept_gi_boost = gi_boost_;
    out.screen.concept_ca_px = lens_ca_px_ * b;
    out.screen.concept_vignette = lens_vignette_ * b;
    out.screen.concept_softness = lens_softness_ * b;
    if (const char* no_soft = std::getenv("PT_CONCEPT_NO_SOFTEN"); no_soft && no_soft[0] == '1') {
        out.screen.concept_softness = 0.0f;
    }
    out.screen.concept_smear_px = lens_smear_px_ * b;
    out.screen.concept_smear_angle_deg = lens_smear_angle_deg_;
    out.screen.concept_grade_active = use_gpu_grade;
    out.screen.concept_saturation = glm::mix(1.0f, filmic_saturation_, b);
    out.screen.concept_contrast = glm::mix(1.0f, filmic_contrast_, b);
    out.screen.concept_highlight_roll = filmic_highlight_roll_ * b;
    out.screen.concept_mid_gamma = glm::mix(1.0f, filmic_mid_gamma_, b);
    out.screen.concept_shadow_tint = glm::mix(glm::vec3(1.0f), filmic_shadow_tint_, b) * blended_scale;
    out.screen.concept_highlight_tint = glm::mix(glm::vec3(1.0f), filmic_highlight_tint_, b) * blended_scale;
    const glm::vec3 active_lift = (filmic_lift_.x >= 0.0f) ? filmic_lift_ : black_lift_;
    out.screen.concept_lift = glm::clamp(active_lift * b, glm::vec3(0.0f), glm::vec3(0.35f));
    out.screen.concept_burnt = filmic_burnt_ * b;
    out.screen.concept_haze_scatter = haze_scatter_ * b;
    out.screen.concept_haze_anisotropy = haze_anisotropy_;
    out.screen.concept_haze_height_falloff = haze_height_falloff_;
    out.screen.concept_haze_max_dist = haze_max_dist_;
    out.screen.concept_haze_base_y = haze_base_y_;
    out.screen.concept_haze_tint = haze_tint_;
    out.screen.concept_vol_density = vol_smoke_density_ * b;
    out.screen.concept_vol_center = vol_smoke_center_;
    out.screen.concept_vol_extents = vol_smoke_extents_;
    out.screen.concept_vol_height_falloff = vol_smoke_height_falloff_;
    out.screen.concept_vol_floor_y = vol_smoke_floor_y_;
    out.screen.concept_vol_albedo = vol_smoke_albedo_;
    out.screen.concept_vol_ambient = vol_smoke_ambient_;
    out.screen.concept_vol_light_gain = vol_smoke_light_gain_;
    out.screen.concept_vol_noise_scale = vol_smoke_noise_scale_;
    out.screen.concept_vol_phase = vol_smoke_phase_;
    out.screen.concept_puffs.clear();
    for (size_t slot = 0; slot < puffs_.size(); ++slot) {
        const auto& [ball, glow] = puffs_[slot];
        if (glow.x + glow.y + glow.z > 1.0e-4f) {
            out.screen.concept_puffs.push_back(ball);
            out.screen.concept_puffs.push_back(glm::vec4(glm::vec3(glow) * b, static_cast<float>(slot) + 0.99f * glow.w));
        }
    }
    out.screen.concept_puff_phase = elapsed_ * 0.23f;

    out.tpp.enabled = true;
    out.tpp.tonemap = true;
    out.tpp.threshold = 0.55f;
    out.tpp.range = 8.0f;
    out.tpp.fog_density = fog_density_ * b;
    out.tpp.fog_self = fog_color_;
    out.tpp.fog_near = fog_near_;
    out.tpp.fog_far = fog_far_;
    out.tpp.fog_falloff = fog_falloff_;
}

bool ConceptLoop::LoadProp(std::string_view name, const std::string& path, const std::string& vac_rel_path) {
    if (name.empty() || path.empty()) return false;
    const std::string key(name);
    if (auto it = prop_by_name_.find(key); it != prop_by_name_.end()) {
        const auto& existing = props_[it->second];
        if ((existing.mesh != nullptr || !existing.rigid_parts.empty()) &&
            (existing.manifest_path.empty() || existing.manifest_path == path)) {
            return true;
        }
    }
    if (auto pit = preloaded_props_.find(key); pit != preloaded_props_.end() &&
        (pit->second.manifest_path.empty() || pit->second.manifest_path == path)) {
        PropInstance p = std::move(pit->second);
        preloaded_props_.erase(pit);
        p.visible = false;
        p.had_prev_anim = false;
        p.had_vertex_motion = false;
        p.anim_dirty = true;
        p.last_anim_frame = -1e9f;
        if (key == "hsh_hand_reach") p.rt_exclude = true;
        p.source_id = next_source_id_++;
        if (auto it = prop_by_name_.find(key); it != prop_by_name_.end()) {
            props_[it->second] = std::move(p);
        } else {
            prop_by_name_[key] = props_.size();
            props_.push_back(std::move(p));
        }
        return true;
    }
    PropInstance p;
    p.name = key;
    p.manifest_path = path;
    p.visible = false;
    if (key == "hsh_hand_reach") p.rt_exclude = true;
    p.source_id = next_source_id_++;
    bool ok = false;
    if (path.ends_with(".json")) {
        ok = LoadPropManifest(path, p);
    } else if (!vac_rel_path.empty()) {
        ok = LoadAnimatedProp(path, vac_rel_path, p);
    } else if (path.starts_with("/Assets/")) {
        p.mesh = LoadVfsFmdl(path, {});
        ok = p.mesh != nullptr;
    } else {
        p.mesh = LoadLocalGlb(path);
        ok = p.mesh != nullptr;
    }
    if (!ok) {
        return false;
    }
    if (auto it = prop_by_name_.find(p.name); it != prop_by_name_.end()) {
        props_[it->second] = std::move(p);
    } else {
        prop_by_name_[p.name] = props_.size();
        props_.push_back(std::move(p));
    }
    return true;
}

void ConceptLoop::SetPropVisible(std::string_view name, bool visible) {
    if (auto it = prop_by_name_.find(std::string(name)); it != prop_by_name_.end()) {
        auto& p = props_[it->second];
        p.visible = visible;
        if (visible && p.anim_dirty && !p.IsSwarmCopy()) {
            SyncPropAnimMesh(p);
        }
        return;
    }
    for (auto& s : statics_) {
        if (s.name == name) {
            s.visible = visible;
        }
    }
}

void ConceptLoop::SetPropTransform(std::string_view name, glm::vec3 pos, glm::vec3 rot_deg, glm::vec3 scale) {
    if (auto it = prop_by_name_.find(std::string(name)); it != prop_by_name_.end()) {
        auto& p = props_[it->second];
        p.pos = pos;
        p.rot_deg = rot_deg;
        p.scale = scale;
        p.use_matrix = false;
    }
}

void ConceptLoop::SetPropMatrix(std::string_view name, const glm::mat4& world) {
    if (auto it = prop_by_name_.find(std::string(name)); it != prop_by_name_.end()) {
        auto& p = props_[it->second];
        p.custom_matrix = world;
        p.use_matrix = true;
    }
}

void ConceptLoop::SetPropTint(std::string_view name, glm::vec4 tint) {
    if (auto it = prop_by_name_.find(std::string(name)); it != prop_by_name_.end()) {
        props_[it->second].tint = tint;
        return;
    }
    for (auto& s : statics_) {
        if (s.name == name) {
            s.tint = tint;
        }
    }
}

void ConceptLoop::SetToyPower(float power) {
    power = std::clamp(power, 0.0f, 1.0f);
    if (power == toy_power_) return;
    toy_power_ = power;
    auto& textures = models_.Textures();
    for (const auto& [index, intensity] : toy_emitters_) {
        if (const auto* src = textures.Material(index)) {
            MaterialGpu m = *src;
            m.params.y = intensity * power;
            textures.UpdateMaterial(index, m);
        }
    }
}

void ConceptLoop::SetPropMaterialScale(std::string_view name, std::string_view material_prefix, float scale) {
    auto it = prop_by_name_.find(std::string(name));
    if (it == prop_by_name_.end()) return;
    PropInstance& p = props_[it->second];
    if (!p.mesh) return;
    TextureManager& textures = models_.Textures();
    const size_t n = std::min(p.mesh->submeshes.size(), p.sub_mat_names.size());
    for (size_t i = 0; i < n; ++i) {
        if (!std::string_view(p.sub_mat_names[i]).starts_with(material_prefix)) continue;
        const uint32_t material = static_cast<uint32_t>(p.mesh->submeshes[i].material);
        auto st = p.mat_scale.find(material);
        if (st != p.mat_scale.end() && std::abs(st->second.second - scale) < 1e-4f) continue;
        const MaterialGpu* cur = textures.Material(p.mesh->submeshes[i].material);
        if (!cur) continue;
        if (st == p.mat_scale.end()) st = p.mat_scale.emplace(material, std::make_pair(cur->albedo_factor, 1.0f)).first;
        MaterialGpu mg = *cur;
        mg.albedo_factor = glm::vec4(glm::vec3(st->second.first) * scale, st->second.first.w);
        textures.UpdateMaterial(p.mesh->submeshes[i].material, mg);
        st->second.second = scale;
    }
}

void ConceptLoop::SetPropAnimFrame(std::string_view name, float frame) {
    auto it = prop_by_name_.find(std::string(name));
    if (it == prop_by_name_.end()) return;
    auto& p = props_[it->second];
    p.anim_frame = frame;
    if (!p.dyn_mesh || !p.anim_cache || !p.anim_cache->Valid()) return;
    if (!p.visible) {
        p.anim_dirty = true;
        return;
    }
    if (!p.IsSwarmCopy()) SyncPropAnimMesh(p);
}

void ConceptLoop::SetPropAnimPlayback(std::string_view name, bool playing, float speed, bool loop) {
    auto it = prop_by_name_.find(std::string(name));
    if (it == prop_by_name_.end()) return;
    auto& p = props_[it->second];
    p.anim_playing = playing;
    p.anim_speed = speed;
    p.anim_loop = loop;
}

bool ConceptLoop::GetPropAnimInfo(std::string_view name, uint32_t& frame_count, float& fps, float& start_frame, float& current_frame) const {
    auto it = prop_by_name_.find(std::string(name));
    if (it == prop_by_name_.end()) return false;
    const auto& p = props_[it->second];
    frame_count = p.anim_frame_count;
    fps = p.anim_fps;
    start_frame = p.anim_start_frame;
    current_frame = p.anim_frame;
    return true;
}

bool ConceptLoop::GetConceptFlag(std::string_view name) const {
    const std::string key(name);
    if (auto it = debug_flags_.find(key); it != debug_flags_.end()) {
        return it->second;
    }
    std::string env_key = "PT_CONCEPT_";
    for (char c : name) {
        if ((c >= 'a' && c <= 'z')) env_key.push_back(static_cast<char>(c - 'a' + 'A'));
        else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) env_key.push_back(c);
        else env_key.push_back('_');
    }
    const std::string val = pt::os::GetEnv(env_key.c_str());
    if (val.empty()) {
        return name == "child_head";
    }
    return val == "1" || val == "true" || val == "TRUE" || val == "on" || val == "ON" || val == "yes" || val == "YES";
}

void ConceptLoop::SetConceptFlag(std::string_view name, bool enabled) {
    debug_flags_[std::string(name)] = enabled;
}

void ConceptLoop::SetLight(std::string_view name, bool enabled, float intensity, glm::vec3 color) {
    if (auto it = light_by_name_.find(std::string(name)); it != light_by_name_.end()) {
        auto& l = lights_[it->second];
        l.enabled = enabled;
        (l.photometric ? l.lumen : l.intensity) = intensity;
        l.color = color;
    }
}

void ConceptLoop::SetLightScales(std::string_view name, float specular, float diffuse) {
    if (auto it = light_by_name_.find(std::string(name)); it != light_by_name_.end()) {
        lights_[it->second].specular_scale = std::max(specular, 0.0f);
        lights_[it->second].diffuse_scale = std::max(diffuse, 0.0f);
    }
}

void ConceptLoop::SetLightPos(std::string_view name, glm::vec3 pos) {
    if (auto it = light_by_name_.find(std::string(name)); it != light_by_name_.end()) {
        lights_[it->second].pos = pos;
    }
}

void ConceptLoop::SetLightAim(std::string_view name, glm::vec3 dir, float umbra_deg, float penumbra_deg, float outer_range) {
    if (auto it = light_by_name_.find(std::string(name)); it != light_by_name_.end()) {
        auto& l = lights_[it->second];
        const float len = glm::length(dir);
        if (len > 1e-4f) l.dir = dir / len;
        if (umbra_deg > 0.0f && penumbra_deg > 0.0f) {
            if (l.photometric) {
                const float outer = std::max(umbra_deg, penumbra_deg);
                const float inner = std::min(umbra_deg, penumbra_deg);
                l.umbra_deg = outer;
                l.penumbra_deg = std::min(inner, std::max(1.0f, outer - 1.0f));
            } else {
                l.umbra_deg = std::min(umbra_deg, penumbra_deg);
                l.penumbra_deg = std::max(std::max(umbra_deg, penumbra_deg), l.umbra_deg + 1.0f);
            }
        } else {
            if (umbra_deg > 0.0f) l.umbra_deg = umbra_deg;
            if (penumbra_deg > 0.0f) l.penumbra_deg = penumbra_deg;
        }
        if (outer_range > 0.0f) l.outer_range = outer_range;
    }
}

void ConceptLoop::SetLook(std::string_view preset, float blend) {
    look_preset_ = std::string(preset);
    look_blend_ = std::clamp(blend, 0.0f, 1.0f);
}

void ConceptLoop::SetAtmosphere(float density, glm::vec3 fog_color, float fog_near, float fog_far, glm::vec3 black_lift) {
    fog_density_ = std::max(0.0f, density);
    fog_color_ = fog_color;
    fog_near_ = fog_near;
    fog_far_ = fog_far;
    black_lift_ = black_lift;
}

void ConceptLoop::SetGrade(glm::vec3 color_scale, float exposure_ev, float start_slope, float end_slope,
                           glm::vec3 ambient_sh, float grain_strength, bool pinned_exposure) {
    color_scale_ = color_scale;
    exposure_ev_ = exposure_ev;
    start_slope_ = std::clamp(start_slope, 0.05f, 3.0f);
    end_slope_ = std::clamp(end_slope, 0.05f, 3.0f);
    ambient_sh_ = glm::max(ambient_sh, glm::vec3(0.0f));
    grain_strength_ = std::max(0.0f, grain_strength);
    pinned_exposure_ = pinned_exposure;
}

void ConceptLoop::SetBloom(float weight, float extraction, float size) {
    bloom_override_ = true;
    bloom_weight_ = std::clamp(weight, 0.0f, 8.0f);
    bloom_extraction_ = std::clamp(extraction, 0.1f, 10.0f);
    bloom_size_ = std::clamp(size, 0.0f, 6.4f);
}

void ConceptLoop::SetDof(bool enabled, float focus_dist, float aperture, float focal_length, bool near_disable, float near_limit) {
    dof_enabled_ = enabled;
    dof_focus_dist_ = std::max(0.0f, focus_dist);
    dof_aperture_ = std::clamp(aperture, 0.7f, 100.0f);
    dof_focal_length_ = std::clamp(focal_length, 10.0f, 200.0f);
    dof_flags_ = near_disable ? 1u : 0u;
    dof_near_limit_ = std::max(0.0f, near_limit);
}

void ConceptLoop::SetDofFocusTarget(bool enabled, glm::vec3 target) {
    dof_focus_target_enabled_ = enabled;
    dof_focus_target_ = target;
}

void ConceptLoop::SetMotionBlur(float shutter_speed) {
    shutter_speed_ = std::clamp(shutter_speed, 0.0f, 0.1f);
}

void ConceptLoop::SetGiBoost(float boost) {
    gi_boost_ = std::clamp(boost, 0.0f, 4.0f);
}

void ConceptLoop::SetLens(float ca_px, float vignette, float softness, float smear_px, float smear_angle_deg) {
    lens_ca_px_ = std::clamp(ca_px, 0.0f, 4.0f);
    lens_vignette_ = std::clamp(vignette, 0.0f, 1.0f);
    lens_softness_ = std::clamp(softness, 0.0f, 3.0f);
    lens_smear_px_ = std::clamp(smear_px, 0.0f, 80.0f);
    lens_smear_angle_deg_ = smear_angle_deg;
}

void ConceptLoop::SetFilmicGrade(float saturation, float contrast, float highlight_roll, float mid_gamma,
                                 glm::vec3 shadow_tint, glm::vec3 highlight_tint, glm::vec3 lift) {
    filmic_grade_active_ = true;
    filmic_saturation_ = std::clamp(saturation, 0.0f, 2.0f);
    filmic_contrast_ = std::clamp(contrast, 0.35f, 1.80f);
    filmic_highlight_roll_ = std::clamp(highlight_roll, 0.0f, 0.95f);
    filmic_mid_gamma_ = std::clamp(mid_gamma, 0.35f, 2.00f);
    filmic_shadow_tint_ = glm::clamp(shadow_tint, glm::vec3(0.2f), glm::vec3(2.0f));
    filmic_highlight_tint_ = glm::clamp(highlight_tint, glm::vec3(0.2f), glm::vec3(2.0f));
    filmic_lift_ = (lift.x < 0.0f) ? glm::vec3(-1.0f) : glm::clamp(lift, glm::vec3(0.0f), glm::vec3(0.35f));
}

void ConceptLoop::SetHaze(float scatter, float anisotropy, float height_falloff, float max_dist, float base_y, glm::vec3 tint) {
    haze_scatter_ = std::clamp(scatter, 0.0f, 0.50f);
    haze_anisotropy_ = std::clamp(anisotropy, -0.85f, 0.85f);
    haze_height_falloff_ = std::clamp(height_falloff, 0.0f, 3.0f);
    haze_max_dist_ = std::clamp(max_dist, 1.0f, 40.0f);
    haze_base_y_ = base_y;
    haze_tint_ = glm::clamp(tint, glm::vec3(0.0f), glm::vec3(3.0f));
}

void ConceptLoop::SetVolSmoke(float density, glm::vec3 center, glm::vec3 extents, float height_falloff, float floor_y,
                              glm::vec3 albedo, float ambient, float light_gain, float noise_scale, float phase) {
    vol_smoke_density_ = std::clamp(density, 0.0f, 6.0f);
    vol_smoke_center_ = center;
    vol_smoke_extents_ = glm::max(extents, glm::vec3(0.1f));
    vol_smoke_height_falloff_ = std::clamp(height_falloff, 0.0f, 6.0f);
    vol_smoke_floor_y_ = floor_y;
    vol_smoke_albedo_ = glm::clamp(albedo, glm::vec3(0.0f), glm::vec3(2.0f));
    vol_smoke_ambient_ = std::clamp(ambient, 0.0f, 1.5f);
    vol_smoke_light_gain_ = std::clamp(light_gain, 0.0f, 12.0f);
    vol_smoke_noise_scale_ = std::clamp(noise_scale, 0.05f, 6.0f);
    vol_smoke_phase_ = phase;
}

void ConceptLoop::SetPuff(int slot, glm::vec3 center, float radius, glm::vec3 light, float wisp) {
    if (slot < 1 || slot > static_cast<int>(gpu::kMaxConceptPuffs)) return;
    if (puffs_.size() < static_cast<size_t>(slot)) puffs_.resize(static_cast<size_t>(slot), {glm::vec4(0.0f, 0.0f, 0.0f, 1.0f), glm::vec4(0.0f)});
    puffs_[slot - 1] = {glm::vec4(center, std::max(radius, 0.01f)), glm::vec4(glm::clamp(light, glm::vec3(0.0f), glm::vec3(8.0f)), std::clamp(wisp, 0.0f, 1.0f))};
}

void ConceptLoop::SetCameraShake(float intensity, float duration) {
    shake_intensity_ = std::max(shake_intensity_, intensity);
    shake_remaining_ = std::max(shake_remaining_, duration);
}

void ConceptLoop::SetTitleOverlay(std::string_view line1, std::string_view line2, float alpha, float ghost_spread, float title_frame) {
    overlay_.line1 = std::string(line1);
    overlay_.line2 = std::string(line2);
    overlay_.alpha = std::clamp(alpha, 0.0f, 1.0f);
    overlay_.ghost_spread = std::max(0.0f, ghost_spread);
    overlay_.title_frame = title_frame;
}

LisaMusicLoop ConceptAmbienceLoop(uint32_t rate, uint64_t frames) {
    const uint64_t guard = std::min<uint64_t>(rate / 2, frames / 6);
    const uint64_t fade = std::min<uint64_t>(rate * 2ull, frames / 4);
    return {guard + fade, frames - guard, fade};
}

namespace {

class AmbienceReader final : public audio::MediaReader {
public:
    AmbienceReader(std::unique_ptr<audio::MediaReader> input, uint32_t channels, uint32_t rate,
                   std::shared_ptr<const std::atomic<float>> target)
        : input_(std::move(input)), target_(std::move(target)), channels_(channels),
          response_(-std::expm1(-1.0f / (0.040f * rate))), gain_(target_->load(std::memory_order_relaxed)) {}

    uint32_t Read(float* out, uint32_t frames) override {
        const uint32_t count = input_->Read(out, frames);
        const float target = target_->load(std::memory_order_relaxed);
        for (uint32_t i = 0; i < count; ++i) {
            gain_ += (target - gain_) * response_;
            for (uint32_t j = 0; j < channels_; ++j) *out++ *= gain_;
        }
        return count;
    }
    bool Seek(uint64_t frame) override {
        if (!input_->Seek(frame)) return false;
        gain_ = target_->load(std::memory_order_relaxed);
        return true;
    }
    uint64_t Position() const override { return input_->Position(); }

private:
    std::unique_ptr<audio::MediaReader> input_;
    std::shared_ptr<const std::atomic<float>> target_;
    uint32_t channels_;
    float response_, gain_;
};

}

std::shared_ptr<const audio::Media> ConceptAmbienceGain(std::shared_ptr<const audio::Media> source,
                                                      std::shared_ptr<const std::atomic<float>> target) {
    if (!source || !target || !source->SampleRate() || !source->Channels()) return nullptr;
    return audio::Media::CreateGenerated(source->Channels(), source->SampleRate(), source->Frames(),
        [source, target]() -> std::unique_ptr<audio::MediaReader> {
            auto reader = source->OpenReader();
            if (!reader) return nullptr;
            return std::make_unique<AmbienceReader>(std::move(reader), source->Channels(), source->SampleRate(), target);
        });
}

void ConceptLoop::SetAmbienceGain(uint32_t handle, float gain) {
    if (const auto it = ambience_gain_.find(handle); it != ambience_gain_.end() && std::isfinite(gain)) {
        it->second->store(std::clamp(gain, 0.0f, 1.0f), std::memory_order_relaxed);
    }
}

uint32_t ConceptLoop::PlayAudio(std::string_view name, const glm::vec3* pos, float volume, bool loop, std::string_view donor_event) {
    GameAudio* audio = game_.Audio();
    if (!audio) return 0;

    if (active_playing_ids_.size() >= 32) {
        std::erase_if(active_playing_ids_, [this, audio](uint32_t id) {
            if (audio->IsPlaying(id)) return false;
            ambience_gain_.erase(id);
            return true;
        });
    }

    if (name.starts_with("pt:")) {
        const std::string ev(name.substr(3));
        const uint32_t pid = audio->PostEvent(ev, pos);
        if (pid) {
            active_playing_ids_.push_back(pid);
        } else {
            LogWarn("concept: P.T. Wwise event '{}' returned 0 (bank not loaded or unknown event)", ev);
        }
        return pid;
    }

    std::string key(name);
    auto it = pcm_cache_.find(key);
    if (it == pcm_cache_.end()) {
        std::filesystem::path p = content_dir_ / "audio" / (key + ".ogg");
        auto ogg_bytes = ReadBinaryFile(p);
        if (!ogg_bytes) {
            LogWarn("concept: missing audio {}", pt::os::PathToUtf8(p));
            return 0;
        }
        LisaDatePcm pcm;
        if (!LisaDateDecodeOgg(*ogg_bytes, pcm)) {
            LogWarn("concept: failed to decode OGG {}", key);
            return 0;
        }
        CachedPcm cached;
        cached.rate = pcm.rate;
        cached.channels = pcm.channels;
        cached.samples = std::move(pcm.samples);
        it = pcm_cache_.emplace(key, std::move(cached)).first;
    }

    LisaDatePcm scaled;
    scaled.rate = it->second.rate;
    scaled.channels = it->second.channels;
    scaled.samples = it->second.samples;
    if (!loop && (volume < 0.99f || volume > 1.01f)) {
        for (int16_t& s : scaled.samples) {
            const float v = std::clamp(static_cast<float>(s) * volume, -32767.0f, 32767.0f);
            s = static_cast<int16_t>(v);
        }
    }
    const auto region = loop && scaled.channels ? ConceptAmbienceLoop(scaled.rate, scaled.samples.size() / scaled.channels)
                                                : LisaMusicLoop{};
    auto media = LisaMusicMedia(std::make_shared<const LisaDatePcm>(std::move(scaled)), region, std::make_shared<LisaMusicState>());
    std::shared_ptr<std::atomic<float>> gain;
    if (loop) {
        gain = std::make_shared<std::atomic<float>>(std::clamp(volume, 0.0f, 1.0f));
        media = ConceptAmbienceGain(std::move(media), gain);
    }
    if (!media) return 0;
    uint32_t pid = 0;
    if (pos && !donor_event.empty()) {
        const uint32_t donor = donor_event == "world" ? pt::audio::kWorldEvent : donor_event == "near" ? pt::audio::kNearEvent : pt::audio::Fnv1Hash32(donor_event);
        pid = audio->PlayMediaAs(media, donor, *pos);
        if (!pid) LogWarn("concept: no 3D donor '{}' for '{}', using external source", donor_event, key);
    }
    if (!pid) pid = audio->PlayMedia(std::move(media), pos);
    if (pid && gain) ambience_gain_[pid] = std::move(gain);
    if (pid) active_playing_ids_.push_back(pid);
    return pid;
}

void ConceptLoop::StopAudio(uint32_t handle, float fade_seconds) {
    if (!handle) return;
    if (GameAudio* audio = game_.Audio()) {
        audio->StopPlayingId(handle, fade_seconds);
    }
    std::erase(active_playing_ids_, handle);
    ambience_gain_.erase(handle);
}

void ConceptLoop::RequestFinish() {
    if (finished_) return;
    finished_ = true;
    LogInfo("concept: loop completed, handing off to post-NG+3 exit sequence");
}

bool ConceptLoop::ForceState(std::string_view state, float time) {
    if (!active_) return false;
    for (auto& p : props_) {
        p.had_prev_anim = false;
        p.had_vertex_motion = false;
    }
    int first = 0;
    const bool ok = game_.Scripts().Vm().CallTableFunction(
        "ConceptLoop", "ForceState", 2, 0,
        [state, time](lua_State* L) {
            lua_pushlstring(L, state.data(), state.size());
            lua_pushnumber(L, time);
        },
        &first);
    SyncSwarmPoses();
    LogInfo("concept: ForceState({}, {:.3f}) -> {}", state, time, ok ? "ok" : "failed");
    return ok;
}

void ConceptLoop::SetCameraOverride(const Camera& cam) {
    camera_override_ = cam;
}

namespace {

uint64_t Fnv1a64(std::string_view s) {
    uint64_t h = 14695981039346656037ull;
    for (unsigned char c : s) {
        h ^= static_cast<uint64_t>(c);
        h *= 1099511628211ull;
    }
    return h;
}

std::vector<uint8_t> EncodeTgaRgba(uint32_t w, uint32_t h, const uint8_t* rgba) {
    std::vector<uint8_t> out(18u + static_cast<size_t>(w) * static_cast<size_t>(h) * 4u, 0u);
    out[2] = 2u;
    out[12] = static_cast<uint8_t>(w & 0xFFu);
    out[13] = static_cast<uint8_t>((w >> 8) & 0xFFu);
    out[14] = static_cast<uint8_t>(h & 0xFFu);
    out[15] = static_cast<uint8_t>((h >> 8) & 0xFFu);
    out[16] = 32u;
    out[17] = 0x28u;
    uint8_t* dst = out.data() + 18;
    const size_t pixels = static_cast<size_t>(w) * static_cast<size_t>(h);
    for (size_t i = 0; i < pixels; ++i) {
        dst[i * 4 + 0] = rgba[i * 4 + 2];
        dst[i * 4 + 1] = rgba[i * 4 + 1];
        dst[i * 4 + 2] = rgba[i * 4 + 0];
        dst[i * 4 + 3] = rgba[i * 4 + 3];
    }
    return out;
}

uint8_t FloatToByte(float v, bool srgb) {
    v = std::clamp(v, 0.0f, 1.0f);
    if (srgb) {
        v = v <= 0.0031308f ? v * 12.92f : 1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f;
    }
    return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f));
}

std::vector<uint8_t> EncodeSolidTga(glm::vec4 color, bool srgb) {
    const uint8_t px[4] = {
        FloatToByte(color.r, srgb),
        FloatToByte(color.g, srgb),
        FloatToByte(color.b, srgb),
        FloatToByte(color.a, false),
    };
    return EncodeTgaRgba(1, 1, px);
}

glm::vec3 QuatToYxzDeg(const glm::quat& q) {
    const glm::mat3 r = glm::mat3_cast(glm::normalize(q));
    const float sx = std::clamp(-r[2][1], -1.0f, 1.0f);
    const float rx = std::asin(sx);
    const float ry = std::atan2(r[2][0], r[2][2]);
    const float rz = std::atan2(r[0][1], r[1][1]);
    return glm::degrees(glm::vec3(rx, ry, rz));
}

void ComputeSubmeshTangents(MeshData& mesh, const SubMesh& sub, bool need_normals, bool need_tangents) {
    const size_t first = static_cast<size_t>(sub.vertex_offset);
    size_t last = first;
    for (uint32_t i = 0; i < sub.index_count; ++i) {
        last = std::max(last, first + mesh.indices[sub.first_index + i]);
    }
    const size_t count = last - first + 1;
    std::vector<glm::vec3> n_sum(count, glm::vec3(0.0f));
    std::vector<glm::vec3> t_sum(count, glm::vec3(0.0f));
    std::vector<glm::vec3> b_sum(count, glm::vec3(0.0f));
    for (uint32_t i = 0; i + 2 < sub.index_count; i += 3) {
        const uint32_t k[3] = {
            mesh.indices[sub.first_index + i],
            mesh.indices[sub.first_index + i + 1],
            mesh.indices[sub.first_index + i + 2],
        };
        const Vertex& a = mesh.vertices[first + k[0]];
        const Vertex& b = mesh.vertices[first + k[1]];
        const Vertex& c = mesh.vertices[first + k[2]];
        const glm::vec3 e1 = b.position - a.position;
        const glm::vec3 e2 = c.position - a.position;
        const glm::vec3 face = glm::cross(e1, e2);
        const glm::vec2 d1 = b.uv0 - a.uv0;
        const glm::vec2 d2 = c.uv0 - a.uv0;
        const float det = d1.x * d2.y - d2.x * d1.y;
        const glm::vec3 t = std::abs(det) > 1e-12f ? (e1 * d2.y - e2 * d1.y) / det : glm::vec3(0.0f);
        const glm::vec3 bt = std::abs(det) > 1e-12f ? (e2 * d1.x - e1 * d2.x) / det : glm::vec3(0.0f);
        for (uint32_t j : k) {
            n_sum[j] += face;
            t_sum[j] += t;
            b_sum[j] += bt;
        }
    }
    for (size_t v = 0; v < count; ++v) {
        Vertex& vertex = mesh.vertices[first + v];
        if (need_normals && glm::length(n_sum[v]) > 1e-12f) {
            vertex.normal = glm::normalize(n_sum[v]);
        }
        if (need_tangents) {
            glm::vec3 t = t_sum[v] - vertex.normal * glm::dot(vertex.normal, t_sum[v]);
            if (glm::length(t) < 1e-8f) {
                t = glm::cross(std::abs(vertex.normal.y) < 0.99f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0), vertex.normal);
            }
            t = glm::normalize(t);
            const float w = glm::dot(glm::cross(vertex.normal, t), b_sum[v]) < 0.0f ? -1.0f : 1.0f;
            vertex.tangent = glm::vec4(t, w);
        }
    }
}

void FinalizeBounds(FmdlModel& out) {
    if (out.mesh.vertices.empty()) {
        out.mesh.bounds_min = glm::vec3(0.0f);
        out.mesh.bounds_max = glm::vec3(0.0f);
        return;
    }
    out.mesh.bounds_min = glm::vec3(1e30f);
    out.mesh.bounds_max = glm::vec3(-1e30f);
    for (const Vertex& v : out.mesh.vertices) {
        out.mesh.bounds_min = glm::min(out.mesh.bounds_min, v.position);
        out.mesh.bounds_max = glm::max(out.mesh.bounds_max, v.position);
    }
}

enum class SetGlbKind { EndSet, Set1E, OpenSet, ToySet };

class EndSetGlbReader {
public:
    bool Parse(std::span<const uint8_t> bytes, const std::string& key_prefix, bool register_textures,
               SetGlbKind kind = SetGlbKind::EndSet) {
        key_prefix_ = key_prefix;
        register_textures_ = register_textures;
        kind_ = kind;
        if (bytes.size() < 20) return false;
        uint32_t magic = 0, version = 0;
        std::memcpy(&magic, bytes.data(), 4);
        std::memcpy(&version, bytes.data() + 4, 4);
        if (magic != 0x46546C67u || version != 2u) return false;

        std::string_view json_view;
        size_t pos = 12;
        while (pos + 8 <= bytes.size()) {
            uint32_t len = 0, type = 0;
            std::memcpy(&len, bytes.data() + pos, 4);
            std::memcpy(&type, bytes.data() + pos + 4, 4);
            pos += 8;
            if (pos + len > bytes.size()) return false;
            if (type == 0x4E4F534Au) {
                json_view = std::string_view(reinterpret_cast<const char*>(bytes.data() + pos), len);
            } else if (type == 0x004E4942u) {
                bin_ = bytes.subspan(pos, len);
            }
            pos += len;
        }
        if (json_view.empty() || bin_.empty()) return false;
        std::string err;
        if (!json::Parse(json_view, doc_, &err) || !doc_.IsObject()) {
            LogWarn("concept: set glb json error: {}", err);
            return false;
        }
        BuildMaterials();
        return true;
    }

    const json::Value& Doc() const { return doc_; }
    const std::vector<FmdlMaterial>& Materials() const { return materials_; }
    bool IsEmissiveMaterial(uint32_t idx) const { return idx < is_emissive_.size() && is_emissive_[idx]; }
    bool IsGlowClipMaterial(uint32_t idx) const { return idx < is_glow_clip_.size() && is_glow_clip_[idx]; }
    uint32_t MaterialRenderFlags(uint32_t idx) const { return idx < render_flags_.size() ? render_flags_[idx] : 0u; }
    uint32_t LampOffMaterialIndex() const { return lamp_off_mat_idx_; }
    uint32_t FanDimMaterialIndex() const { return fan_dim_mat_idx_; }
    uint32_t EndFanVeilMaterialIndex() const { return end_fan_veil_mat_idx_; }
    uint32_t EndSmokeBurstMaterialIndex() const { return end_smoke_burst_mat_idx_; }
    uint32_t EndCornerFogMaterialIndex() const { return end_corner_fog_mat_idx_; }
    uint32_t ToyFloorMistVioletMaterialIndex() const { return toy_floor_mist_violet_idx_; }
    uint32_t ToyFloorMistGlowMaterialIndex() const { return toy_floor_mist_glow_idx_; }
    uint32_t ToyFloorMistCyanMaterialIndex() const { return toy_floor_mist_cyan_idx_; }
    uint32_t ToyFloorMistGreenMaterialIndex() const { return toy_floor_mist_green_idx_; }
    uint32_t ToyDoorway1EHdrIndex() const { return toy_doorway_1e_hdr_idx_; }

    glm::mat4 NodeLocalMatrix(const json::Value& node, glm::vec3* out_pos = nullptr, glm::vec3* out_rot_deg = nullptr,
                              glm::vec3* out_scale = nullptr) const {
        if (const json::Value* m = node.Find("matrix"); m && m->Size() == 16) {
            glm::mat4 mat(1.0f);
            for (int c = 0; c < 4; ++c) {
                for (int r = 0; r < 4; ++r) {
                    mat[c][r] = static_cast<float>(m->At(static_cast<size_t>(c * 4 + r))->number);
                }
            }
            if (out_pos) *out_pos = glm::vec3(mat[3]);
            if (out_rot_deg) *out_rot_deg = glm::vec3(0.0f);
            if (out_scale) *out_scale = glm::vec3(1.0f);
            return mat;
        }
        const glm::vec3 t = ReadVec3(node.Find("translation"), glm::vec3(0.0f));
        const glm::quat q = ReadQuat(node.Find("rotation"), glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
        const glm::vec3 s = ReadVec3(node.Find("scale"), glm::vec3(1.0f));
        if (out_pos) *out_pos = t;
        if (out_rot_deg) *out_rot_deg = QuatToYxzDeg(q);
        if (out_scale) *out_scale = s;
        return glm::translate(glm::mat4(1.0f), t) * glm::mat4_cast(q) * glm::scale(glm::mat4(1.0f), s);
    }

    void AppendMeshPrimitives(int mesh_index, const glm::mat4& transform, FmdlModel& out, int emissive_filter = 0,
                              int32_t material_override = -1, uint32_t extra_render_flags = 0u,
                              int glow_clip_filter = 0, int clip_z_mode = 0, float clip_z = 0.0f) const {
        const json::Value* meshes = doc_.Find("meshes");
        const json::Value* mesh = meshes ? meshes->At(static_cast<size_t>(mesh_index)) : nullptr;
        const json::Value* prims = mesh ? mesh->Find("primitives") : nullptr;
        if (!prims || !prims->IsArray()) return;
        const bool mirrored = glm::determinant(glm::mat3(transform)) < 0.0f;
        const glm::mat3 normal_mat = glm::transpose(glm::inverse(glm::mat3(transform)));

        for (size_t pi = 0; pi < prims->Size(); ++pi) {
            const json::Value& prim = *prims->At(pi);
            if (static_cast<int>(prim.Number("mode", 4.0)) != 4) continue;
            const json::Value* mi_val = prim.Find("material");
            const uint32_t orig_mat = mi_val ? static_cast<uint32_t>(mi_val->number) : 0u;
            const bool em = IsEmissiveMaterial(orig_mat);
            if (emissive_filter == 1 && em) continue;
            if (emissive_filter == 2 && !em) continue;
            const bool gc = IsGlowClipMaterial(orig_mat);
            if (glow_clip_filter == 1 && gc) continue;
            if (glow_clip_filter == 2 && !gc) continue;

            const json::Value* attrs = prim.Find("attributes");
            const json::Value* pos_acc = attrs ? attrs->Find("POSITION") : nullptr;
            if (!pos_acc) continue;
            std::vector<float> positions, normals, tangents, uv0, uv1, indices;
            int comps = 0;
            if (!ReadAccessor(static_cast<int>(pos_acc->number), positions, comps) || comps != 3) continue;
            const size_t count = positions.size() / 3;
            auto read_opt = [&](const char* attr, std::vector<float>& dst, int want) {
                const json::Value* a = attrs->Find(attr);
                int c = 0;
                if (!a || !ReadAccessor(static_cast<int>(a->number), dst, c) || c < want || dst.size() / static_cast<size_t>(c) != count) {
                    dst.clear();
                }
            };
            read_opt("NORMAL", normals, 3);
            read_opt("TANGENT", tangents, 4);
            read_opt("TEXCOORD_0", uv0, 2);
            read_opt("TEXCOORD_1", uv1, 2);
            if (const json::Value* idx_acc = prim.Find("indices")) {
                int c = 0;
                if (!ReadAccessor(static_cast<int>(idx_acc->number), indices, c) || c != 1) continue;
            } else {
                indices.resize(count);
                for (size_t k = 0; k < count; ++k) indices[k] = static_cast<float>(k);
            }

            std::vector<Vertex> src_verts;
            src_verts.reserve(count);
            for (size_t v = 0; v < count; ++v) {
                Vertex vert;
                vert.position = glm::vec3(transform * glm::vec4(positions[v * 3], positions[v * 3 + 1], positions[v * 3 + 2], 1.0f));
                if (!normals.empty()) {
                    const glm::vec3 n = normal_mat * glm::vec3(normals[v * 3], normals[v * 3 + 1], normals[v * 3 + 2]);
                    const float nl = glm::length(n);
                    vert.normal = nl > 1e-6f ? (n / nl) : glm::vec3(0.0f, 1.0f, 0.0f);
                }
                if (!tangents.empty()) {
                    const glm::vec3 t = glm::mat3(transform) * glm::vec3(tangents[v * 4], tangents[v * 4 + 1], tangents[v * 4 + 2]);
                    const float tl = glm::length(t);
                    vert.tangent = glm::vec4(tl > 1e-6f ? (t / tl) : glm::vec3(1.0f, 0.0f, 0.0f), tangents[v * 4 + 3] < 0.0f ? -1.0f : 1.0f);
                }
                if (!uv0.empty()) vert.uv0 = glm::vec2(uv0[v * 2], uv0[v * 2 + 1]);
                if (!uv1.empty()) vert.uv1 = glm::vec2(uv1[v * 2], uv1[v * 2 + 1]);
                src_verts.push_back(vert);
            }

            const uint32_t base = static_cast<uint32_t>(out.mesh.vertices.size());
            SubMesh sub;
            sub.first_index = static_cast<uint32_t>(out.mesh.indices.size());
            sub.vertex_offset = static_cast<int32_t>(base);

            uint32_t emitted_verts = 0u;
            if (clip_z_mode == 0) {
                out.mesh.vertices.insert(out.mesh.vertices.end(), src_verts.begin(), src_verts.end());
                emitted_verts = static_cast<uint32_t>(count);
                for (size_t k = 0; k + 2 < indices.size(); k += 3) {
                    const uint32_t a = static_cast<uint32_t>(indices[k]);
                    const uint32_t b = static_cast<uint32_t>(indices[k + 1]);
                    const uint32_t c = static_cast<uint32_t>(indices[k + 2]);
                    if (a >= count || b >= count || c >= count) continue;
                    out.mesh.indices.push_back(a);
                    out.mesh.indices.push_back(mirrored ? c : b);
                    out.mesh.indices.push_back(mirrored ? b : c);
                }
            } else {
                for (size_t k = 0; k + 2 < indices.size(); k += 3) {
                    const uint32_t ia = static_cast<uint32_t>(indices[k]);
                    const uint32_t ib = static_cast<uint32_t>(indices[mirrored ? k + 2 : k + 1]);
                    const uint32_t ic = static_cast<uint32_t>(indices[mirrored ? k + 1 : k + 2]);
                    if (ia >= count || ib >= count || ic >= count) continue;
                    if (clip_z_mode == 1) {
                        ClipTriangleZMax(src_verts[ia], src_verts[ib], src_verts[ic], clip_z,
                                         out.mesh.vertices, out.mesh.indices, base);
                    } else {
                        ClipTriangleZMin(src_verts[ia], src_verts[ib], src_verts[ic], clip_z,
                                         out.mesh.vertices, out.mesh.indices, base);
                    }
                }
                emitted_verts = static_cast<uint32_t>(out.mesh.vertices.size()) - base;
            }
            sub.index_count = static_cast<uint32_t>(out.mesh.indices.size()) - sub.first_index;
            if (sub.index_count == 0) continue;

            const uint32_t mat_idx = (material_override >= 0) ? static_cast<uint32_t>(material_override)
                                                              : (orig_mat < materials_.size() ? orig_mat : 0u);
            sub.material = mat_idx;
            if (normals.empty() || tangents.empty()) {
                ComputeSubmeshTangents(out.mesh, sub, normals.empty(), tangents.empty());
            }

            FmdlMeshInfo info;
            info.material = mat_idx;
            info.vertex_count = emitted_verts;
            info.index_count = sub.index_count;
            info.render_flags = MaterialRenderFlags(mat_idx) | extra_render_flags;
            out.mesh.submeshes.push_back(sub);
            out.meshes.push_back(info);
        }
    }

    void ExtractCollisionTriangles(int mesh_index, const glm::mat4& world, std::vector<GeomTriangle>& out_tris) const {
        const json::Value* meshes = doc_.Find("meshes");
        const json::Value* mesh = meshes ? meshes->At(static_cast<size_t>(mesh_index)) : nullptr;
        const json::Value* prims = mesh ? mesh->Find("primitives") : nullptr;
        if (!prims || !prims->IsArray()) return;
        const bool mirrored = glm::determinant(glm::mat3(world)) < 0.0f;
        for (size_t pi = 0; pi < prims->Size(); ++pi) {
            const json::Value& prim = *prims->At(pi);
            if (static_cast<int>(prim.Number("mode", 4.0)) != 4) continue;
            const json::Value* attrs = prim.Find("attributes");
            const json::Value* pos_acc = attrs ? attrs->Find("POSITION") : nullptr;
            if (!pos_acc) continue;
            std::vector<float> positions, indices;
            int comps = 0;
            if (!ReadAccessor(static_cast<int>(pos_acc->number), positions, comps) || comps != 3) continue;
            const size_t count = positions.size() / 3;
            if (const json::Value* idx_acc = prim.Find("indices")) {
                int c = 0;
                if (!ReadAccessor(static_cast<int>(idx_acc->number), indices, c) || c != 1) continue;
            } else {
                indices.resize(count);
                for (size_t k = 0; k < count; ++k) indices[k] = static_cast<float>(k);
            }
            for (size_t k = 0; k + 2 < indices.size(); k += 3) {
                const uint32_t i0 = static_cast<uint32_t>(indices[k]);
                const uint32_t i1 = static_cast<uint32_t>(indices[mirrored ? k + 2 : k + 1]);
                const uint32_t i2 = static_cast<uint32_t>(indices[mirrored ? k + 1 : k + 2]);
                if (i0 >= count || i1 >= count || i2 >= count) continue;
                GeomTriangle gt;
                gt.a = glm::vec3(world * glm::vec4(positions[i0 * 3], positions[i0 * 3 + 1], positions[i0 * 3 + 2], 1.0f));
                gt.b = glm::vec3(world * glm::vec4(positions[i1 * 3], positions[i1 * 3 + 1], positions[i1 * 3 + 2], 1.0f));
                gt.c = glm::vec3(world * glm::vec4(positions[i2 * 3], positions[i2 * 3 + 1], positions[i2 * 3 + 2], 1.0f));
                gt.node = 0;
                gt.shape_flags = 0x200;
                gt.tags = 0x700;
                out_tris.push_back(gt);
            }
        }
    }

private:
    std::optional<std::span<const uint8_t>> BufferView(int bv_idx) const {
        const json::Value* bvs = doc_.Find("bufferViews");
        const json::Value* bv = (bvs && bv_idx >= 0) ? bvs->At(static_cast<size_t>(bv_idx)) : nullptr;
        if (!bv) return std::nullopt;
        const size_t off = static_cast<size_t>(bv->Number("byteOffset", 0.0));
        const size_t len = static_cast<size_t>(bv->Number("byteLength", 0.0));
        if (off + len > bin_.size()) return std::nullopt;
        return bin_.subspan(off, len);
    }

    bool ReadAccessor(int acc_idx, std::vector<float>& out, int& comps) const {
        const json::Value* accs = doc_.Find("accessors");
        const json::Value* acc = (accs && acc_idx >= 0) ? accs->At(static_cast<size_t>(acc_idx)) : nullptr;
        if (!acc || !acc->Find("bufferView")) return false;
        const int bv_idx = static_cast<int>(acc->Number("bufferView", -1.0));
        const auto view = BufferView(bv_idx);
        if (!view) return false;
        const std::string type = acc->String("type");
        comps = type == "SCALAR" ? 1 : type == "VEC2" ? 2 : type == "VEC3" ? 3 : type == "VEC4" ? 4 : 0;
        if (comps == 0) return false;
        const int comp_type = static_cast<int>(acc->Number("componentType", 0.0));
        const size_t csize = (comp_type == 5120 || comp_type == 5121) ? 1u : (comp_type == 5122 || comp_type == 5123) ? 2u : 4u;
        const size_t count = static_cast<size_t>(acc->Number("count", 0.0));
        const size_t offset = static_cast<size_t>(acc->Number("byteOffset", 0.0));
        const json::Value* bv = doc_.Find("bufferViews")->At(static_cast<size_t>(bv_idx));
        const size_t stride = std::max<size_t>(static_cast<size_t>(bv->Number("byteStride", 0.0)), csize * static_cast<size_t>(comps));
        const bool norm = acc->Bool("normalized", false);
        if (count > 0 && offset + (count - 1) * stride + csize * static_cast<size_t>(comps) > view->size()) return false;
        out.resize(count * static_cast<size_t>(comps));
        for (size_t i = 0; i < count; ++i) {
            const uint8_t* p = view->data() + offset + i * stride;
            for (int c = 0; c < comps; ++c, p += csize) {
                float v = 0.0f;
                switch (comp_type) {
                case 5120: { int8_t x; std::memcpy(&x, p, 1); v = norm ? std::max(x / 127.0f, -1.0f) : static_cast<float>(x); break; }
                case 5121: { uint8_t x = *p; v = norm ? x / 255.0f : static_cast<float>(x); break; }
                case 5122: { int16_t x; std::memcpy(&x, p, 2); v = norm ? std::max(x / 32767.0f, -1.0f) : static_cast<float>(x); break; }
                case 5123: { uint16_t x; std::memcpy(&x, p, 2); v = norm ? x / 65535.0f : static_cast<float>(x); break; }
                case 5125: { uint32_t x; std::memcpy(&x, p, 4); v = static_cast<float>(x); break; }
                case 5126: std::memcpy(&v, p, 4); break;
                }
                out[i * static_cast<size_t>(comps) + static_cast<size_t>(c)] = v;
            }
        }
        return true;
    }

    std::optional<std::span<const uint8_t>> ImageBytesByTexIndex(int tex_idx, int& out_img_idx) const {
        out_img_idx = -1;
        const json::Value* texs = doc_.Find("textures");
        const json::Value* tex = (texs && tex_idx >= 0) ? texs->At(static_cast<size_t>(tex_idx)) : nullptr;
        if (!tex || !tex->Find("source")) return std::nullopt;
        out_img_idx = static_cast<int>(tex->Number("source", -1.0));
        const json::Value* imgs = doc_.Find("images");
        const json::Value* img = (imgs && out_img_idx >= 0) ? imgs->At(static_cast<size_t>(out_img_idx)) : nullptr;
        if (!img || !img->Find("bufferView")) return std::nullopt;
        return BufferView(static_cast<int>(img->Number("bufferView", -1.0)));
    }

    static float Hash2D(int ix, int iy, uint32_t seed) {
        uint32_t h = static_cast<uint32_t>(ix) * 374761393u + static_cast<uint32_t>(iy) * 668265263u + seed * 1442695041u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return static_cast<float>((h ^ (h >> 16)) & 0xFFFFu) / 65535.0f;
    }

    static float TileValueNoise(float u, float v, int px, int py, uint32_t seed) {
        const float gx = u * static_cast<float>(px);
        const float gy = v * static_cast<float>(py);
        const int x0 = static_cast<int>(std::floor(gx));
        const int y0 = static_cast<int>(std::floor(gy));
        const float fx = gx - static_cast<float>(x0);
        const float fy = gy - static_cast<float>(y0);
        const float sx = fx * fx * (3.0f - 2.0f * fx);
        const float sy = fy * fy * (3.0f - 2.0f * fy);
        auto wrap = [](int k, int p) { int r = k % p; return r < 0 ? r + p : r; };
        const int ax = wrap(x0, px), bx = wrap(x0 + 1, px);
        const int ay = wrap(y0, py), by = wrap(y0 + 1, py);
        const float v00 = Hash2D(ax, ay, seed);
        const float v10 = Hash2D(bx, ay, seed);
        const float v01 = Hash2D(ax, by, seed);
        const float v11 = Hash2D(bx, by, seed);
        return (v00 * (1.0f - sx) + v10 * sx) * (1.0f - sy) + (v01 * (1.0f - sx) + v11 * sx) * sy;
    }

    static float TileFbm(float u, float v, int px, int py, uint32_t seed) {
        return 0.54f * TileValueNoise(u, v, px, py, seed)
             + 0.28f * TileValueNoise(u, v, px * 2, py * 2, seed + 17u)
             + 0.18f * TileValueNoise(u, v, px * 4, py * 4, seed + 53u);
    }

    void RegisterDoor2DirtyWetFloor(FmdlMaterial& fm) {
        const std::string alb_stem = key_prefix_ + "_door2_wetfloor_srgb";
        const std::string nrm_stem = key_prefix_ + "_door2_wetfloor_nrm";
        const std::string srm_stem = key_prefix_ + "_door2_wetfloor_srm";
        if (register_textures_ && registered_stems_.insert(alb_stem).second) {
            constexpr uint32_t kW = 1024, kH = 1024;
            std::vector<uint8_t> alb(kW * kH * 4u);
            std::vector<uint8_t> nrm(kW * kH * 4u);
            std::vector<uint8_t> srm(kW * kH * 4u);
            std::vector<float> height(kW * kH);
            constexpr int kBoards = 9;
            for (uint32_t y = 0; y < kH; ++y) {
                const float v = static_cast<float>(y) / static_cast<float>(kH);
                const float bv = v * static_cast<float>(kBoards);
                const int bidx = static_cast<int>(std::floor(bv));
                const float bf = bv - static_cast<float>(bidx);
                const float seam_v = std::min(bf, 1.0f - bf);
                const float seam_t = 1.0f - std::clamp(seam_v / 0.052f, 0.0f, 1.0f);
                const float seam_core = seam_t * seam_t;
                const float seam_ao   = 1.0f - std::clamp(seam_v / 0.145f, 0.0f, 1.0f);
                const float board_tone = 0.74f + 0.36f * Hash2D(bidx, 11, 701u);
                const float board_warm = 0.96f + 0.07f * Hash2D(bidx, 37, 703u);
                for (uint32_t x = 0; x < kW; ++x) {
                    const float u = static_cast<float>(x) / static_cast<float>(kW);
                    const float butt_pos = std::fmod(u + Hash2D(bidx, 23, 709u), 1.0f);
                    const float butt_d = std::min(butt_pos, 1.0f - butt_pos);
                    const float butt_t = 1.0f - std::clamp(butt_d / 0.020f, 0.0f, 1.0f);
                    const float butt_groove = butt_t * butt_t;
                    const float seam_dust = TileFbm(u, v, 8, 8, 787u);
                    const float groove = std::max(seam_core, butt_groove * 0.75f) * (0.45f + 0.55f * (1.0f - seam_dust));

                    const float grain = TileFbm(u, v, 14, 128, 719u + static_cast<uint32_t>(bidx * 13));
                    const float fine_grain = TileValueNoise(u, v, 28, 220, 723u + static_cast<uint32_t>(bidx * 7));
                    const float grit  = TileValueNoise(u, v, 96, 96, 727u);
                    const float dirt1 = TileFbm(u, v, 4, 4, 733u);
                    const float dirt2 = TileFbm(u, v, 14, 14, 743u);
                    const float blotch = std::clamp((dirt1 * 0.58f + dirt2 * 0.42f - 0.24f) * 2.35f, 0.0f, 1.0f);
                    const float grime = std::clamp(blotch * 0.74f + seam_ao * 0.34f + (1.0f - grit) * 0.22f, 0.0f, 1.0f);
                    const float dust_n = TileFbm(u, v, 5, 5, 751u);
                    const float dust_m = TileValueNoise(u, v, 20, 20, 761u);
                    const float dust_fleck = TileValueNoise(u, v, 52, 52, 773u);
                    const float dust = std::clamp(((dust_n * 0.56f + dust_m * 0.44f) - 0.30f) * 2.60f, 0.0f, 1.0f);
                    const float scuff = std::clamp((dirt2 - 0.46f) * 2.50f, 0.0f, 1.0f) * (1.0f - 0.5f * groove);

                    const float wood_v = 0.70f * grain + 0.30f * fine_grain;
                    float base_r = (0.345f + 0.155f * wood_v + 0.105f * scuff) * board_tone * board_warm;
                    float base_g = (0.278f + 0.122f * wood_v + 0.084f * scuff) * board_tone;
                    float base_b = (0.202f + 0.088f * wood_v + 0.060f * scuff) * board_tone / board_warm;
                    const float dust_patch = std::clamp((dust_n * 0.45f + dust_m * 0.55f - 0.36f) * 3.25f, 0.0f, 1.0f);
                    const float dust_k = std::clamp(0.42f * dust + 0.46f * dust_patch + 0.32f * dust * dust_fleck + 0.24f * scuff, 0.0f, 0.85f);
                    base_r = base_r * (1.0f - dust_k) + 0.640f * dust_k;
                    base_g = base_g * (1.0f - dust_k) + 0.575f * dust_k;
                    base_b = base_b * (1.0f - dust_k) + 0.470f * dust_k;

                    const float dark_k = (1.0f - 0.38f * grime) * (1.0f - 0.32f * groove);
                    base_r = std::clamp(base_r * dark_k + 0.018f, 0.016f, 0.72f);
                    base_g = std::clamp(base_g * dark_k + 0.015f, 0.013f, 0.64f);
                    base_b = std::clamp(base_b * dark_k + 0.012f, 0.010f, 0.52f);

                    const size_t idx = (y * kW + x) * 4u;
                    alb[idx + 0] = FloatToByte(base_r, false);
                    alb[idx + 1] = FloatToByte(base_g, false);
                    alb[idx + 2] = FloatToByte(base_b, false);
                    alb[idx + 3] = 255u;

                    const float rough = std::clamp(0.76f + 0.17f * dust + 0.10f * grime - 0.14f * scuff + 0.12f * groove, 0.66f, 0.97f);
                    const float spec  = std::clamp((0.11f + 0.07f * scuff - 0.06f * dust) * (1.0f - 0.65f * groove), 0.02f, 0.17f);
                    const float refl  = std::clamp((0.020f + 0.022f * scuff - 0.014f * dust) * (1.0f - 0.80f * groove), 0.004f, 0.042f);
                    srm[idx + 0] = FloatToByte(spec, false);
                    srm[idx + 1] = FloatToByte(rough, false);
                    srm[idx + 2] = FloatToByte(refl, false);
                    srm[idx + 3] = 255u;

                    height[y * kW + x] = -0.38f * groove - 0.12f * seam_ao + 0.16f * wood_v + 0.10f * grit - 0.06f * grime;
                }
            }
            for (uint32_t y = 0; y < kH; ++y) {
                const uint32_t ym = (y + kH - 1u) % kH, yp = (y + 1u) % kH;
                for (uint32_t x = 0; x < kW; ++x) {
                    const uint32_t xm = (x + kW - 1u) % kW, xp = (x + 1u) % kW;
                    const float dhdx = (height[y * kW + xp] - height[y * kW + xm]) * 2.1f;
                    const float dhdy = (height[yp * kW + x] - height[ym * kW + x]) * 2.1f;
                    const glm::vec3 n = glm::normalize(glm::vec3(-dhdx, -dhdy, 1.0f));
                    const size_t idx = (y * kW + x) * 4u;
                    nrm[idx + 0] = 128u;
                    nrm[idx + 1] = FloatToByte(0.5f - 0.5f * n.y, false);
                    nrm[idx + 2] = 128u;
                    nrm[idx + 3] = FloatToByte(0.5f + 0.5f * n.x, false);
                }
            }
            mods::RegisterGenerated(alb_stem + ".png", EncodeTgaRgba(kW, kH, alb.data()));
            mods::RegisterGenerated(nrm_stem + ".png", EncodeTgaRgba(kW, kH, nrm.data()));
            mods::RegisterGenerated(srm_stem + ".png", EncodeTgaRgba(kW, kH, srm.data()));
        }
        fm.textures.emplace_back("Base_Tex_SRGB", alb_stem);
        fm.textures.emplace_back("NormalMap_Tex_NRM", nrm_stem);
        fm.textures.emplace_back("SpecularMap_Tex_LIN", srm_stem);
    }

    std::string RegisterSoftBloodAlbedo(int tex_idx) {
        int img_idx = -1;
        const auto raw = ImageBytesByTexIndex(tex_idx, img_idx);
        if (!raw) return {};
        const std::string stem = std::format("{}_img{}_blood_soft_srgb", key_prefix_, img_idx);
        if (register_textures_ && registered_stems_.insert(stem).second) {
            int w = 0, h = 0, ch = 0;
            unsigned char* px = stbi_load_from_memory(raw->data(), static_cast<int>(raw->size()), &w, &h, &ch, 4);
            if (px && w > 0 && h > 0) {
                const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
                std::vector<uint8_t> out(n * 4u);
                for (size_t i = 0; i < n; ++i) {
                    const float r = px[i * 4 + 0] / 255.0f;
                    const float g = px[i * 4 + 1] / 255.0f;
                    const float b = px[i * 4 + 2] / 255.0f;
                    const float a = px[i * 4 + 3] / 255.0f;
                    if (a > 0.008f) {
                        const float cr = std::clamp(std::pow(std::max(r, 0.0f), 0.66f) * 1.05f, 0.0f, 1.0f);
                        const float cg = std::clamp(std::pow(std::max(g, 0.0f), 0.74f) * 0.92f, 0.0f, 1.0f);
                        const float cb = std::clamp(std::pow(std::max(b, 0.0f), 0.76f) * 0.90f, 0.0f, 1.0f);
                        out[i * 4 + 0] = FloatToByte(cr, false);
                        out[i * 4 + 1] = FloatToByte(cg, false);
                        out[i * 4 + 2] = FloatToByte(cb, false);
                        out[i * 4 + 3] = FloatToByte(std::clamp(a * 0.78f, 0.0f, 1.0f), false);
                    } else {
                        out[i * 4 + 0] = 0u;
                        out[i * 4 + 1] = 0u;
                        out[i * 4 + 2] = 0u;
                        out[i * 4 + 3] = 0u;
                    }
                }
                stbi_image_free(px);
                mods::RegisterGenerated(stem + ".png", EncodeTgaRgba(static_cast<uint32_t>(w), static_cast<uint32_t>(h), out.data()));
            } else if (px) {
                stbi_image_free(px);
            }
        }
        return stem;
    }

    std::string RegisterEndSmokeCloudTex(const char* tag, uint32_t seed) {
        const std::string stem = std::format("{}_smoke_{}_srgb", key_prefix_, tag);
        if (register_textures_ && registered_stems_.insert(stem).second) {
            constexpr uint32_t kW = 256, kH = 256;
            std::vector<uint8_t> rgba(kW * kH * 4u);
            for (uint32_t y = 0; y < kH; ++y) {
                const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(kH);
                const float dy = (v - 0.5f) * 2.0f;
                for (uint32_t x = 0; x < kW; ++x) {
                    const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(kW);
                    const float dx = (u - 0.5f) * 2.0f;
                    const float r2 = dx * dx + dy * dy;
                    const float edge = std::clamp(1.0f - std::sqrt(r2), 0.0f, 1.0f);
                    const float ft = std::clamp(edge / 0.48f, 0.0f, 1.0f);
                    const float env = ft * ft * (3.0f - 2.0f * ft);
                    const bool is_burst = (std::string_view(tag) == "burst");
                    const float n1 = TileFbm(u, v, is_burst ? 4 : 3, is_burst ? 3 : 3, seed);
                    const float n2 = TileFbm(u * (is_burst ? 1.4f : 1.0f), v, is_burst ? 8 : 6, is_burst ? 6 : 6, seed + 31u);
                    const float wisp = std::clamp((0.55f * n1 + 0.45f * n2 - (is_burst ? 0.24f : 0.14f)) * (is_burst ? 1.85f : 1.55f), 0.0f, 1.0f);
                    const float alpha = std::clamp(env * (is_burst ? (0.14f + 0.64f * wisp) : (0.36f + 0.56f * wisp)), 0.0f, 1.0f);
                    const float lum = std::clamp(0.72f + 0.28f * wisp, 0.62f, 1.0f);
                    const size_t idx = (y * kW + x) * 4u;
                    rgba[idx + 0] = FloatToByte(lum, false);
                    rgba[idx + 1] = FloatToByte(lum, false);
                    rgba[idx + 2] = FloatToByte(lum, false);
                    rgba[idx + 3] = FloatToByte(alpha, false);
                }
            }
            mods::RegisterGenerated(stem + ".png", EncodeTgaRgba(kW, kH, rgba.data()));
        }
        return stem;
    }

    std::string SharedStem(int img_idx, std::span<const uint8_t> bytes, std::string_view use) {
        auto [it, fresh] = image_hashes_.try_emplace(img_idx, 0u);
        if (fresh) it->second = Fnv1a64({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
        return std::format("/Assets/concept/shared_{:016x}_{}", it->second, use);
    }

    static bool ClaimShared(const std::string& stem) {
        static std::mutex mutex;
        static std::unordered_set<std::string> claimed;
        const std::scoped_lock lock(mutex);
        return claimed.insert(stem).second;
    }

    std::string RegisterRawAlbedo(int tex_idx) {
        int img_idx = -1;
        const auto raw = ImageBytesByTexIndex(tex_idx, img_idx);
        if (!raw) return {};
        const std::string stem = SharedStem(img_idx, *raw, "srgb");
        if (register_textures_ && ClaimShared(stem)) {
            mods::RegisterGenerated(stem + ".png", std::vector<uint8_t>(raw->begin(), raw->end()));
        }
        return stem;
    }

    std::string RegisterNeutralizedWindowGlassAlbedo(int tex_idx) {
        int img_idx = -1;
        const auto raw = ImageBytesByTexIndex(tex_idx, img_idx);
        if (!raw) return {};
        const std::string stem = std::format("{}_img{}_win_neutral_srgb", key_prefix_, img_idx);
        if (register_textures_ && registered_stems_.insert(stem).second) {
            int w = 0, h = 0, ch = 0;
            unsigned char* px = stbi_load_from_memory(raw->data(), static_cast<int>(raw->size()), &w, &h, &ch, 4);
            if (px && w > 0 && h > 0) {
                const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
                std::vector<uint8_t> out(n * 4u);
                for (size_t i = 0; i < n; ++i) {
                    const float r = static_cast<float>(px[i * 4 + 0]);
                    const float g = static_cast<float>(px[i * 4 + 1]);
                    const float b = static_cast<float>(px[i * 4 + 2]);
                    const float purple = std::min(r, b) - g;
                    if (purple > 5.0f) {
                        const float lum = std::max(0.299f * r + 0.587f * g + 0.114f * b, std::max(r, b) * 0.94f);
                        const float t = std::clamp((purple - 5.0f) / 14.0f, 0.0f, 1.0f) * 0.88f;
                        out[i * 4 + 0] = static_cast<uint8_t>(std::clamp(std::lround(r + (lum * 0.97f - r) * t), 0L, 255L));
                        out[i * 4 + 1] = static_cast<uint8_t>(std::clamp(std::lround(g + (lum * 0.99f - g) * t), 0L, 255L));
                        out[i * 4 + 2] = static_cast<uint8_t>(std::clamp(std::lround(b + (lum * 1.01f - b) * t), 0L, 255L));
                    } else {
                        out[i * 4 + 0] = px[i * 4 + 0];
                        out[i * 4 + 1] = px[i * 4 + 1];
                        out[i * 4 + 2] = px[i * 4 + 2];
                    }
                    out[i * 4 + 3] = px[i * 4 + 3];
                }
                stbi_image_free(px);
                mods::RegisterGenerated(stem + ".png", EncodeTgaRgba(static_cast<uint32_t>(w), static_cast<uint32_t>(h), out.data()));
            } else {
                if (px) stbi_image_free(px);
                mods::RegisterGenerated(stem + ".png", std::vector<uint8_t>(raw->begin(), raw->end()));
            }
        }
        return stem;
    }

    std::string RegisterFeatheredMistAlbedo(int tex_idx, float edge_pad = 0.24f) {
        int img_idx = -1;
        const auto raw = ImageBytesByTexIndex(tex_idx, img_idx);
        if (!raw) return {};
        const std::string stem = std::format("{}_img{}_mist_feathered_srgb", key_prefix_, img_idx);
        if (register_textures_ && registered_stems_.insert(stem).second) {
            int w = 0, h = 0, ch = 0;
            unsigned char* px = stbi_load_from_memory(raw->data(), static_cast<int>(raw->size()), &w, &h, &ch, 4);
            if (px && w > 0 && h > 0) {
                std::vector<uint8_t> out(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
                auto sstep = [](float e0, float e1, float x) {
                    float t = std::clamp((x - e0) / std::max(e1 - e0, 1e-5f), 0.0f, 1.0f);
                    return t * t * (3.0f - 2.0f * t);
                };
                for (int y = 0; y < h; ++y) {
                    const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(h);
                    const float ev = sstep(0.0f, edge_pad, v) * sstep(0.0f, edge_pad, 1.0f - v);
                    const float dy = v * 2.0f - 1.0f;
                    for (int x = 0; x < w; ++x) {
                        const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(w);
                        const float eu = sstep(0.0f, edge_pad, u) * sstep(0.0f, edge_pad, 1.0f - u);
                        const float dx = u * 2.0f - 1.0f;
                        const float r = std::sqrt(dx * dx + dy * dy);
                        const float rad = 1.0f - sstep(0.32f, 0.96f, r);
                        const float mask = std::pow(std::max(eu * ev * rad, 0.0f), 1.85f);
                        const size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4u;
                        out[idx + 0] = px[idx + 0];
                        out[idx + 1] = px[idx + 1];
                        out[idx + 2] = px[idx + 2];
                        const float a = (static_cast<float>(px[idx + 3]) / 255.0f) * mask;
                        out[idx + 3] = static_cast<uint8_t>(std::clamp(std::lround(a * 255.0f), 0L, 255L));
                    }
                }
                stbi_image_free(px);
                mods::RegisterGenerated(stem + ".png", EncodeTgaRgba(static_cast<uint32_t>(w), static_cast<uint32_t>(h), out.data()));
            } else {
                if (px) stbi_image_free(px);
                mods::RegisterGenerated(stem + ".png", std::vector<uint8_t>(raw->begin(), raw->end()));
            }
        }
        return stem;
    }

    std::string RegisterSwizzledNormal(int tex_idx, float scale = 1.0f) {
        int img_idx = -1;
        const auto raw = ImageBytesByTexIndex(tex_idx, img_idx);
        if (!raw) return {};
        const int scale_pct = static_cast<int>(std::lround(std::clamp(scale, 0.0f, 2.0f) * 100.0f));
        const std::string stem = SharedStem(img_idx, *raw, std::format("nrm_{}", scale_pct));
        if (register_textures_ && ClaimShared(stem)) {
            int w = 0, h = 0, ch = 0;
            unsigned char* px = stbi_load_from_memory(raw->data(), static_cast<int>(raw->size()), &w, &h, &ch, 4);
            if (px && w > 0 && h > 0) {
                const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
                std::vector<uint8_t> fox(n * 4u);
                const float sc = std::clamp(scale, 0.0f, 2.0f);
                for (size_t i = 0; i < n; ++i) {
                    const float fx = (px[i * 4 + 0] / 255.0f - 0.5f) * sc + 0.5f;
                    const float fy = (px[i * 4 + 1] / 255.0f - 0.5f) * sc + 0.5f;
                    const uint8_t nx = FloatToByte(fx, false);
                    const uint8_t ny_gl = FloatToByte(fy, false);
                    fox[i * 4 + 0] = 128u;
                    fox[i * 4 + 1] = static_cast<uint8_t>(255u - ny_gl);
                    fox[i * 4 + 2] = 128u;
                    fox[i * 4 + 3] = nx;
                }
                stbi_image_free(px);
                mods::RegisterGenerated(stem + ".png", EncodeTgaRgba(static_cast<uint32_t>(w), static_cast<uint32_t>(h), fox.data()));
            } else if (px) {
                stbi_image_free(px);
            }
        }
        return stem;
    }

    std::string RegisterSrm(size_t mat_idx, int mr_tex_idx, float rf, float mf) {
        int img_idx = -1;
        const auto raw = mr_tex_idx >= 0 ? ImageBytesByTexIndex(mr_tex_idx, img_idx) : std::nullopt;
        const std::string stem = raw ? SharedStem(img_idx, *raw, std::format("srm_{}_{}", std::lround(rf * 1000.0f), std::lround(mf * 1000.0f)))
                                     : std::format("{}_mat{}_srm", key_prefix_, mat_idx);
        if (register_textures_ && (raw ? ClaimShared(stem) : registered_stems_.insert(stem).second)) {
            if (raw) {
                int w = 0, h = 0, ch = 0;
                unsigned char* px = stbi_load_from_memory(raw->data(), static_cast<int>(raw->size()), &w, &h, &ch, 4);
                if (px && w > 0 && h > 0) {
                    const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
                    std::vector<uint8_t> srm(n * 4u);
                    for (size_t i = 0; i < n; ++i) {
                        const float rough = std::clamp((px[i * 4 + 1] / 255.0f) * rf, 0.04f, 1.0f);
                        const float metal = std::clamp((px[i * 4 + 2] / 255.0f) * mf, 0.0f, 1.0f);
                        const float smooth = 1.0f - rough;
                        const float dielectric_spec = glm::mix(0.03f, 0.14f, smooth * smooth);
                        const float spec = glm::mix(dielectric_spec, 0.85f, metal);
                        const float refl = std::clamp(spec * smooth * smooth * (0.20f + 0.60f * metal), 0.0f, 1.0f);
                        srm[i * 4 + 0] = FloatToByte(spec, false);
                        srm[i * 4 + 1] = FloatToByte(rough, false);
                        srm[i * 4 + 2] = FloatToByte(refl, false);
                        srm[i * 4 + 3] = 255u;
                    }
                    stbi_image_free(px);
                    mods::RegisterGenerated(stem + ".png", EncodeTgaRgba(static_cast<uint32_t>(w), static_cast<uint32_t>(h), srm.data()));
                    return stem;
                }
                if (px) stbi_image_free(px);
            }
            const float rough = std::clamp(rf, 0.04f, 1.0f);
            const float metal = std::clamp(mf, 0.0f, 1.0f);
            const float smooth = 1.0f - rough;
            const float dielectric_spec = glm::mix(0.03f, 0.14f, smooth * smooth);
            const float spec = glm::mix(dielectric_spec, 0.85f, metal);
            const float refl = std::clamp(spec * smooth * smooth * (0.20f + 0.60f * metal), 0.0f, 1.0f);
            mods::RegisterGenerated(stem + ".png", EncodeSolidTga(glm::vec4(spec, rough, refl, 1.0f), false));
        }
        return stem;
    }

    std::string RegisterSolidAlbedo(size_t mat_idx, glm::vec4 factor) {
        const std::string stem = std::format("{}_mat{}_col_srgb", key_prefix_, mat_idx);
        if (register_textures_ && registered_stems_.insert(stem).second) {
            mods::RegisterGenerated(stem + ".png", EncodeSolidTga(factor, true));
        }
        return stem;
    }

    static void ApplyNativeMaterial(FmdlMaterial& fm, const json::Value& m) {
        const json::Value* extras = m.Find("extras");
        const json::Value* native = (extras && extras->IsObject()) ? extras->Find("pt_native") : nullptr;
        if (!native || !native->IsObject() || fm.shader != "fox_3ddf_blin") return;
        if (const json::Value* textures = native->Find("textures"); textures && textures->IsObject()) {
            for (const auto& [name, value] : textures->object) {
                if (!value.IsString() || value.string.empty()) continue;
                const std::string key = name;
                std::erase_if(fm.textures, [&key](const auto& entry) { return entry.first == key; });
                fm.textures.emplace_back(key, value.string);
            }
        }
        if (const json::Value* vectors = native->Find("vectors"); vectors && vectors->IsObject()) {
            for (const auto& [name, value] : vectors->object) {
                glm::vec4 v(0.0f);
                for (size_t c = 0; c < 4 && c < value.Size(); ++c) v[static_cast<int>(c)] = static_cast<float>(value.At(c)->number);
                const std::string key = name;
                std::erase_if(fm.vectors, [&key](const auto& entry) { return entry.first == key; });
                fm.vectors.emplace_back(key, v);
            }
        }
    }

    void BuildMaterials() {
        const json::Value* mats = doc_.Find("materials");
        const size_t count = (mats && mats->IsArray()) ? mats->Size() : 0u;
        materials_.clear();
        is_emissive_.clear();
        is_glow_clip_.clear();
        render_flags_.clear();

        for (size_t i = 0; i < count; ++i) {
            const json::Value& m = *mats->At(i);
            FmdlMaterial fm;
            fm.name = m.String("name", std::format("set_mat_{}", i));
            const std::string alpha_mode = m.String("alphaMode", "OPAQUE");
            const bool double_sided = m.Bool("doubleSided", false);
            const json::Value* pbr = m.Find("pbrMetallicRoughness");
            glm::vec4 base_factor(1.0f);
            if (const json::Value* bf = pbr ? pbr->Find("baseColorFactor") : nullptr; bf && bf->Size() == 4) {
                for (int c = 0; c < 4; ++c) base_factor[c] = static_cast<float>(bf->At(static_cast<size_t>(c))->number);
            }
            const float rf = pbr ? static_cast<float>(pbr->Number("roughnessFactor", 1.0)) : 0.8f;
            const float mf = pbr ? static_cast<float>(pbr->Number("metallicFactor", 0.0)) : 0.0f;

            glm::vec3 emissive(0.0f);
            if (const json::Value* ef = m.Find("emissiveFactor"); ef && ef->Size() >= 3) {
                emissive = glm::vec3(static_cast<float>(ef->At(0)->number),
                                     static_cast<float>(ef->At(1)->number),
                                     static_cast<float>(ef->At(2)->number));
            }
            float emissive_strength = 1.0f;
            if (const json::Value* exts = m.Find("extensions"); exts && exts->IsObject()) {
                if (const json::Value* es = exts->Find("KHR_materials_emissive_strength"); es && es->IsObject()) {
                    emissive_strength = static_cast<float>(es->Number("emissiveStrength", 1.0));
                }
            }
            const int et_idx = m.Find("emissiveTexture") ? static_cast<int>(m.Find("emissiveTexture")->Number("index", -1.0)) : -1;
            const int bt_idx = (pbr && pbr->Find("baseColorTexture"))
                                   ? static_cast<int>(pbr->Find("baseColorTexture")->Number("index", -1.0))
                                   : -1;
            const float em_peak = std::max({emissive.r, emissive.g, emissive.b});
            const float em_max = em_peak * emissive_strength;

            bool mat_is_emissive = false;
            bool mat_is_glow_clip = false;
            uint32_t flags = 0u;

            if (kind_ == SetGlbKind::OpenSet || kind_ == SetGlbKind::ToySet || kind_ == SetGlbKind::Set1E) {
                const bool is_toy = (kind_ == SetGlbKind::ToySet);
                const bool is_1e = (kind_ == SetGlbKind::Set1E);
                const bool is_1e_lamp_mat = is_1e && (fm.name == "Mat_1E_LampFrostedGlass" || fm.name == "Mat_1E_LampBulbCore" ||
                                                      fm.name == "Mat_1E_LampGlow");
                const bool blend_emissive = (alpha_mode == "BLEND") && (em_max > 1e-4f || et_idx >= 0 || fm.name == "Mat_1E_LampGlow");
                const bool opaque_emissive = (alpha_mode != "BLEND") && (em_max > 0.02f || (is_1e_lamp_mat && fm.name != "Mat_1E_LampGlow"));
                if (blend_emissive || opaque_emissive) {
                    fm.shader = "fox_3dfw_constant_srgb";
                    fm.technique = "fox3DFW_Constant_SRGB";
                    std::string base;
                    const bool feather_mist = (is_toy && (fm.name.starts_with("Mat_MistPurple_") ||
                                                          fm.name.starts_with("Mat_MistFloor_") ||
                                                          fm.name.starts_with("Mat_Robot1_Mist") ||
                                                          fm.name == "Mat_Doorway1E_Glow" ||
                                                          fm.name == "Mat_MistGrey_1I")) ||
                                              (is_1e && fm.name == "Mat_1E_LampGlow");
                    const bool neutralize_win = !is_toy && !is_1e && (fm.name == "Mat_WindowGlass_Broken" ||
                                                                      fm.name == "Mat_WindowGlass_Intact" ||
                                                                      fm.name == "Mat_Window1_GlowCore");
                    const int src_tex = et_idx >= 0 ? et_idx : bt_idx;
                    if (src_tex >= 0) {
                        if (feather_mist) {
                            base = RegisterFeatheredMistAlbedo(src_tex, 0.28f);
                        } else if (neutralize_win) {
                            base = RegisterNeutralizedWindowGlassAlbedo(src_tex);
                        } else {
                            base = RegisterRawAlbedo(src_tex);
                        }
                    }
                    if (base.empty()) base = RegisterSolidAlbedo(i, glm::vec4(1.0f));
                    fm.textures.emplace_back("Base_Tex_SRGB", base);
                    glm::vec3 self_col = em_peak > 1e-5f ? (emissive / em_peak) : glm::vec3(1.0f);
                    float self_alpha = blend_emissive ? ((et_idx >= 0 || bt_idx >= 0) ? 1.0f : base_factor.a) : 1.0f;
                    float em_scale = is_toy ? (blend_emissive ? kToyMistEmissiveScale : kToyBulbEmissiveScale)
                                            : kOpenEmissiveScale;
                    if (!is_toy && !is_1e) {
                        if (fm.name == "Mat_ExteriorSky_Backdrop") {
                            self_col = glm::vec3(1.00f, 1.00f, 1.00f);
                            em_scale = 456.0f;
                        } else if (fm.name == "Mat_Window1_GlowCore" || fm.name == "Mat_ExteriorSky") {
                            self_col = glm::vec3(1.00f, 0.99f, 0.96f);
                            em_scale = 308.0f;
                        } else if (fm.name == "Mat_WindowGlass_Broken" || fm.name == "Mat_WindowGlass_Intact") {
                            self_col = glm::vec3(1.00f, 0.99f, 0.96f);
                            em_scale = 66.0f;
                        }
                    }
                    if (is_1e) {
                        if (fm.name == "Mat_1E_LampBulbCore") {
                            self_col = glm::vec3(1.00f, 0.97f, 0.88f);
                            em_scale = 60.0f;
                        } else if (fm.name == "Mat_1E_LampFrostedGlass") {
                            self_col = glm::vec3(1.00f, 0.97f, 0.88f);
                            em_scale = 40.0f;
                        } else if (fm.name == "Mat_1E_LampGlow") {
                            self_col = glm::vec3(1.00f, 0.96f, 0.88f);
                            self_alpha = 0.85f;
                            em_scale = 48.0f;
                        } else if (fm.name == "Mat_1E_ToyLamp_PinkOrb") {
                            self_col = glm::vec3(1.00f, 0.32f, 0.86f);
                            em_scale = 115.0f;
                        } else if (fm.name == "Mat_1E_ToyLamp_PurpleOrb") {
                            self_col = glm::vec3(0.92f, 0.36f, 0.98f);
                            em_scale = 42.0f;
                        }
                    }
                    if (is_toy) {
                        if (fm.name == "Mat_UFO_Dome") {
                            self_alpha = 0.42f;
                        } else if (fm.name == "Mat_Doorway1E_Glow") {
                            self_alpha = 0.52f;
                            em_scale = 52.0f;
                            self_col = glm::vec3(1.00f, 0.96f, 0.88f);
                        } else if (fm.name == "Mat_MistGrey_1I") {
                            self_alpha = 0.42f;
                            em_scale = 14.0f;
                        } else if (fm.name == "Mat_MistPurple_Strong") {
                            self_alpha = 1.25f;
                            em_scale = 68.0f;
                        } else if (fm.name == "Mat_MistPurple_Med" || fm.name == "Mat_MistPurple_Soft") {
                            self_alpha = 1.05f;
                            em_scale = 58.0f;
                            self_col = glm::vec3(0.76f, 0.62f, 1.00f);
                        } else if (fm.name == "Mat_MistFloor_Veil" || fm.name == "Mat_MistFloor_VeilSoft") {
                            self_alpha = 1.80f;
                            em_scale = 72.0f;
                            self_col = glm::vec3(0.74f, 0.64f, 1.00f);
                        } else if (fm.name == "Mat_Robot1_MistFloor") {
                            self_alpha = 1.10f;
                            em_scale = 48.0f;
                        } else if (fm.name == "Mat_Robot1_MistHalo") {
                            self_alpha = 1.20f;
                            em_scale = 55.0f;
                        } else if (fm.name == "Mat_PinkDoll_LightRing") {
                            self_alpha = 0.93f;
                            em_scale = 61.0f;
                            self_col = glm::vec3(1.00f, 0.65f, 0.29f);
                        } else if (fm.name == "Mat_DomeFace_Blue") {
                            em_scale = 210.0f;
                            self_col = glm::vec3(0.45f, 0.80f, 1.00f);
                        } else if (fm.name == "Mat_DomeFace_Orange") {
                            em_scale = 220.0f;
                            self_col = glm::vec3(1.00f, 0.22f, 0.015f);
                        } else if (fm.name == "Mat_DomeFace_Violet") {
                            em_scale = 200.0f;
                            self_col = glm::vec3(0.68f, 0.24f, 1.00f);
                        } else if (fm.name.starts_with("Mat_DomeFace_")) {
                            em_scale = 215.0f;
                        } else if (fm.name.starts_with("Mat_DomePaw_")) {
                            em_scale = 80.0f;
                        } else if (fm.name == "Mat_Robot2_AmberBulb") {
                            em_scale = 115.0f;
                            self_col = glm::vec3(1.00f, 0.24f, 0.01f);
                        } else if (fm.name == "Mat_Robot2_Chest") {
                            em_scale = 115.0f;
                            self_col = glm::vec3(0.42f, 0.26f, 1.00f);
                        } else if (fm.name == "Mat_UFO_BulbGreen") {
                            em_scale = 110.0f;
                            self_col = glm::vec3(0.05f, 1.00f, 0.10f);
                        } else if (fm.name == "Mat_UFO_BulbYellow") {
                            em_scale = 110.0f;
                            self_col = glm::vec3(1.00f, 0.84f, 0.03f);
                        } else if (fm.name == "Mat_UFO_BulbRed") {
                            em_scale = 100.0f;
                            self_col = glm::vec3(1.00f, 0.10f, 0.04f);
                        } else if (fm.name == "Mat_Robot1_Chest") {
                            em_scale = 22.0f;
                            self_col = glm::vec3(1.00f, 0.34f, 0.72f);
                        } else if (fm.name.starts_with("Mat_Robot")) {
                            em_scale = 85.0f;
                        }
                    }
                    const float self_int = (em_max > 1e-5f ? em_max : 1.0f) * em_scale;
                    fm.vectors.emplace_back("SelfColor", glm::vec4(self_col, self_alpha));
                    fm.vectors.emplace_back("SelfColorIntensity", glm::vec4(self_int, 0.0f, 0.0f, 0.0f));
                    flags = 0x120u;
                    mat_is_emissive = true;
                    mat_is_glow_clip = blend_emissive;
                } else if (alpha_mode == "BLEND") {
                    fm.shader = "fox_3ddc_blin";
                    fm.technique = "fox3DDC_Blin_NC";
                    std::string base = bt_idx >= 0 ? RegisterRawAlbedo(bt_idx) : std::string{};
                    if (base.empty()) base = RegisterSolidAlbedo(i, base_factor);
                    fm.textures.emplace_back("Base_Tex_SRGB", base);
                    const int mr_idx = (pbr && pbr->Find("metallicRoughnessTexture"))
                                           ? static_cast<int>(pbr->Find("metallicRoughnessTexture")->Number("index", -1.0))
                                           : -1;
                    fm.textures.emplace_back("SpecularMap_Tex_LIN", RegisterSrm(i, mr_idx, rf, mf));
                    flags = 0x120u;
                } else {
                    fm.shader = "fox_3ddf_blin";
                    fm.technique = double_sided ? "fox3DDF_Blin_NC" : "fox3DDF_Blin";
                    const bool is_robot1_tin = is_toy && (fm.name == "Mat_Robot1_Tin");
                    std::string base;
                    if (is_robot1_tin) {
                        base = RegisterSolidAlbedo(i, glm::vec4(0.012f, 0.015f, 0.024f, 1.0f));
                    } else if (bt_idx >= 0) {
                        base = RegisterRawAlbedo(bt_idx);
                    }
                    if (base.empty()) base = RegisterSolidAlbedo(i, base_factor);
                    fm.textures.emplace_back("Base_Tex_SRGB", base);
                    if (const json::Value* nt = m.Find("normalTexture")) {
                        const float nscale = static_cast<float>(nt->Number("scale", 1.0));
                        const std::string nrm = RegisterSwizzledNormal(static_cast<int>(nt->Number("index", -1.0)), nscale);
                        if (!nrm.empty()) fm.textures.emplace_back("NormalMap_Tex_NRM", nrm);
                    }
                    const int mr_idx = is_robot1_tin ? -1
                                     : ((pbr && pbr->Find("metallicRoughnessTexture"))
                                            ? static_cast<int>(pbr->Find("metallicRoughnessTexture")->Number("index", -1.0))
                                            : -1);
                    const float eff_rf = is_robot1_tin ? 0.96f
                                       : rf;
                    const float eff_mf = is_robot1_tin ? 0.02f : mf;
                    fm.textures.emplace_back("SpecularMap_Tex_LIN", RegisterSrm(i, mr_idx, eff_rf, eff_mf));
                    if (double_sided) flags |= 0x20u;
                    if (alpha_mode == "MASK") flags |= 0x80u | 0x4000u;
                }
                ApplyNativeMaterial(fm, m);
                materials_.push_back(std::move(fm));
                is_emissive_.push_back(mat_is_emissive);
                is_glow_clip_.push_back(mat_is_glow_clip);
                render_flags_.push_back(flags);
                continue;
            }

            const bool has_emissive = (fm.name != "Mat_FanFlankVent") && (glm::length(emissive) > 1e-4f);
            mat_is_glow_clip = false;

            if (has_emissive) {
                fm.shader = "fox_3dfw_constant_srgb";
                fm.technique = "fox3DFW_Constant_SRGB";
                std::string base = bt_idx >= 0 ? RegisterRawAlbedo(bt_idx) : std::string{};
                if (base.empty()) base = RegisterSolidAlbedo(i, glm::vec4(1.0f));
                fm.textures.emplace_back("Base_Tex_SRGB", base);
                glm::vec3 self_col = emissive;
                float self_alpha = 1.0f;
                float self_int = emissive_strength * 7.5f;
                if (fm.name == "Mat_FanBacklight") {
                    self_col = glm::vec3(0.60f, 0.92f, 1.00f);
                    self_int = 960.0f;
                } else if (fm.name == "Mat_FanHazeCard") {
                    self_col = glm::vec3(0.58f, 0.90f, 1.00f);
                    self_alpha = 0.98f;
                    self_int = 68.0f;
                    mat_is_glow_clip = true;
                } else if (fm.name == "Mat_CorridorLampGlass_On") {
                    self_col = glm::vec3(0.94f, 0.98f, 0.90f);
                    self_int = 260.0f;
                } else if (fm.name == "Mat_StairwellBulbGlow") {
                    self_col = glm::vec3(1.00f, 0.96f, 0.86f);
                    self_int = 1150.0f;
                }
                if (alpha_mode == "BLEND") {
                    mat_is_glow_clip = true;
                }
                fm.vectors.emplace_back("SelfColor", glm::vec4(self_col, self_alpha));
                fm.vectors.emplace_back("SelfColorIntensity", glm::vec4(self_int, 0.0f, 0.0f, 0.0f));
                flags = 0x120u;
            } else if (alpha_mode == "BLEND") {
                fm.shader = "fox_3ddc_blin";
                fm.technique = "fox3DDC_Blin_NC";
                const bool is_blood = fm.name.starts_with("Mat_blood_");
                std::string base = bt_idx >= 0
                    ? (is_blood ? RegisterSoftBloodAlbedo(bt_idx) : RegisterRawAlbedo(bt_idx))
                    : std::string{};
                if (base.empty()) base = RegisterSolidAlbedo(i, base_factor);
                fm.textures.emplace_back("Base_Tex_SRGB", base);
                if (const json::Value* nt = m.Find("normalTexture")) {
                    const std::string nrm = RegisterSwizzledNormal(static_cast<int>(nt->Number("index", -1.0)));
                    if (!nrm.empty()) fm.textures.emplace_back("NormalMap_Tex_NRM", nrm);
                }
                const int mr_idx = (pbr && pbr->Find("metallicRoughnessTexture"))
                                       ? static_cast<int>(pbr->Find("metallicRoughnessTexture")->Number("index", -1.0))
                                       : -1;
                const float eff_rf = is_blood ? std::max(rf, 0.72f) : rf;
                fm.textures.emplace_back("SpecularMap_Tex_LIN", RegisterSrm(i, mr_idx, eff_rf, mf));
                flags = 0x120u;
            } else {
                fm.shader = "fox_3ddf_blin";
                fm.technique = double_sided ? "fox3DDF_Blin_NC" : "fox3DDF_Blin";
                std::string base = bt_idx >= 0 ? RegisterRawAlbedo(bt_idx) : std::string{};
                const bool is_mirror = fm.name == "Mat_paint_mirror";
                if (base.empty()) {
                    base = RegisterSolidAlbedo(i, is_mirror ? glm::vec4(0.06f, 0.07f, 0.08f, 1.0f) : base_factor);
                }
                fm.textures.emplace_back("Base_Tex_SRGB", base);
                if (const json::Value* nt = m.Find("normalTexture")) {
                    const std::string nrm = RegisterSwizzledNormal(static_cast<int>(nt->Number("index", -1.0)));
                    if (!nrm.empty()) fm.textures.emplace_back("NormalMap_Tex_NRM", nrm);
                }
                const int mr_idx = (pbr && pbr->Find("metallicRoughnessTexture"))
                                       ? static_cast<int>(pbr->Find("metallicRoughnessTexture")->Number("index", -1.0))
                                       : -1;
                const bool is_flank_vent = (fm.name == "Mat_FanFlankVent");
                const float eff_rf = (fm.name == "Mat_CorridorFloor") ? std::max(rf, 0.58f)
                                   : is_mirror                        ? 0.92f
                                   : is_flank_vent                    ? 0.88f
                                   : rf;
                const float eff_mf = (is_mirror || is_flank_vent) ? 0.0f : mf;
                const int eff_mr_idx = (is_mirror || is_flank_vent) ? -1 : mr_idx;
                if (is_flank_vent && !fm.textures.empty()) {
                    fm.textures[0].second = RegisterSolidAlbedo(i, glm::vec4(0.032f, 0.040f, 0.052f, 1.0f));
                }
                fm.textures.emplace_back("SpecularMap_Tex_LIN", RegisterSrm(i, eff_mr_idx, eff_rf, eff_mf));
                if (double_sided) flags |= 0x20u;
                if (alpha_mode == "MASK") flags |= 0x80u | 0x4000u;
            }
            ApplyNativeMaterial(fm, m);
            materials_.push_back(std::move(fm));
            is_emissive_.push_back(has_emissive);
            is_glow_clip_.push_back(mat_is_glow_clip);
            render_flags_.push_back(flags);
        }

        auto add_smoke_mat = [&](const char* mname, const char* tag, uint32_t seed, glm::vec3 self_col, float self_int, float self_alpha = 1.0f) {
            const uint32_t idx = static_cast<uint32_t>(materials_.size());
            FmdlMaterial sm;
            sm.name = mname;
            sm.shader = "fox_3dfw_constant_srgb";
            sm.technique = "fox3DFW_Constant_SRGB";
            sm.textures.emplace_back("Base_Tex_SRGB", RegisterEndSmokeCloudTex(tag, seed));
            sm.vectors.emplace_back("SelfColor", glm::vec4(self_col, self_alpha));
            sm.vectors.emplace_back("SelfColorIntensity", glm::vec4(self_int, 0.0f, 0.0f, 0.0f));
            materials_.push_back(std::move(sm));
            is_emissive_.push_back(true);
            is_glow_clip_.push_back(true);
            render_flags_.push_back(0x120u);
            return idx;
        };

        if (kind_ == SetGlbKind::ToySet) {
            toy_floor_mist_violet_idx_ = add_smoke_mat("Mat_ToyFloorMistViolet", "toy_mv", 733u, glm::vec3(0.36f, 0.22f, 0.78f),  8.5f, 0.22f);
            toy_floor_mist_glow_idx_   = add_smoke_mat("Mat_ToyFloorMistGlow",   "toy_mg", 761u, glm::vec3(0.68f, 0.20f, 0.82f), 11.5f, 0.24f);
            toy_floor_mist_cyan_idx_   = add_smoke_mat("Mat_ToyFloorMistCyan",   "toy_mc", 797u, glm::vec3(0.18f, 0.56f, 0.92f), 10.5f, 0.22f);
            toy_floor_mist_green_idx_  = add_smoke_mat("Mat_ToyFloorMistGreen",  "toy_mn", 823u, glm::vec3(0.30f, 0.78f, 0.36f),  8.0f, 0.18f);
            toy_doorway_1e_hdr_idx_    = add_smoke_mat("Mat_ToyDoorway1EHdr",    "door1e", 859u, glm::vec3(1.00f, 0.95f, 0.84f),  7.8f, 0.90f);
        }

        if (kind_ == SetGlbKind::OpenSet || kind_ == SetGlbKind::ToySet || kind_ == SetGlbKind::Set1E) {
            return;
        }

        lamp_off_mat_idx_ = static_cast<uint32_t>(materials_.size());
        FmdlMaterial off_mat;
        off_mat.name = "Mat_CorridorLampGlass_Off";
        off_mat.shader = "fox_3ddf_blin";
        off_mat.technique = "fox3DDF_Blin_NC";
        off_mat.textures.emplace_back("Base_Tex_SRGB", RegisterSolidAlbedo(lamp_off_mat_idx_, glm::vec4(0.035f, 0.042f, 0.042f, 1.0f)));
        off_mat.textures.emplace_back("SpecularMap_Tex_LIN", RegisterSrm(lamp_off_mat_idx_, -1, 0.25f, 0.0f));
        materials_.push_back(std::move(off_mat));
        is_emissive_.push_back(false);
        is_glow_clip_.push_back(false);
        render_flags_.push_back(0x120u);

        fan_dim_mat_idx_ = static_cast<uint32_t>(materials_.size());
        FmdlMaterial fan_dim;
        fan_dim.name = "Mat_FanDim";
        fan_dim.shader = "fox_3ddf_blin";
        fan_dim.technique = "fox3DDF_Blin_NC";
        fan_dim.textures.emplace_back("Base_Tex_SRGB", RegisterSolidAlbedo(fan_dim_mat_idx_, glm::vec4(0.028f, 0.048f, 0.075f, 1.0f)));
        fan_dim.textures.emplace_back("SpecularMap_Tex_LIN", RegisterSrm(fan_dim_mat_idx_, -1, 0.78f, 0.0f));
        materials_.push_back(std::move(fan_dim));
        is_emissive_.push_back(false);
        is_glow_clip_.push_back(false);
        render_flags_.push_back(0x120u);

        end_fan_veil_mat_idx_    = add_smoke_mat("Mat_EndFanVeil",    "fanveil", 907u, glm::vec3(0.38f, 0.78f, 1.00f),  68.0f, 0.28f);
        end_smoke_burst_mat_idx_ = add_smoke_mat("Mat_EndSmokeBurst", "burst",   919u, glm::vec3(0.46f, 0.62f, 0.76f),  14.0f, 0.56f);
        end_corner_fog_mat_idx_  = add_smoke_mat("Mat_EndCornerFog",  "corner",  937u, glm::vec3(0.30f, 0.48f, 0.64f),   5.0f, 0.36f);
    }

    std::string key_prefix_;
    bool register_textures_ = true;
    SetGlbKind kind_ = SetGlbKind::EndSet;
    json::Value doc_;
    std::span<const uint8_t> bin_;
    std::vector<FmdlMaterial> materials_;
    std::vector<bool> is_emissive_;
    std::vector<bool> is_glow_clip_;
    std::vector<uint32_t> render_flags_;
    uint32_t lamp_off_mat_idx_ = 0;
    uint32_t fan_dim_mat_idx_ = 0;
    uint32_t end_fan_veil_mat_idx_ = 0;
    uint32_t end_smoke_burst_mat_idx_ = 0;
    uint32_t end_corner_fog_mat_idx_ = 0;
    uint32_t toy_floor_mist_violet_idx_ = 0;
    uint32_t toy_floor_mist_glow_idx_ = 0;
    uint32_t toy_floor_mist_cyan_idx_ = 0;
    uint32_t toy_floor_mist_green_idx_ = 0;
    uint32_t toy_doorway_1e_hdr_idx_ = 0;
    std::unordered_set<std::string> registered_stems_;
    std::unordered_map<int, uint64_t> image_hashes_;
};

void ApplyGlowClipFlags(TextureManager& textures, const GpuMesh& gpu_mesh, const FmdlModel& src_model,
                        const EndSetGlbReader& reader) {
    bool updated = false;
    const size_t n = std::min(gpu_mesh.submeshes.size(), src_model.mesh.submeshes.size());
    for (size_t i = 0; i < n; ++i) {
        if (!reader.IsGlowClipMaterial(src_model.mesh.submeshes[i].material)) continue;
        const MaterialGpu* cur = textures.Material(gpu_mesh.submeshes[i].material);
        if (!cur) continue;
        MaterialGpu mg = *cur;
        mg.flags |= gpu::kMatGlowClip;
        textures.UpdateMaterial(gpu_mesh.submeshes[i].material, mg);
        updated = true;
    }
    if (updated) {
        textures.FlushMaterials();
    }
}

}

bool ConceptLoop::LoadOpenSet(const std::string& glb_rel_path, const std::string& lights_rel_path, uint64_t& next_lid) {
    const std::filesystem::path full = ResolveAssetPath(glb_rel_path);
    const auto bytes = ReadModelFile(full);
    if (!bytes) {
        LogWarn("concept: opening set glb not found: {}", pt::os::PathToUtf8(full));
        return false;
    }
    const std::string key_prefix = std::format("/Assets/concept/open_set_{:016x}", Fnv1a64(glb_rel_path));
    const bool need_tex = (open_set_converted_key_ != key_prefix);

    EndSetGlbReader reader;
    if (!reader.Parse(*bytes, key_prefix, need_tex, SetGlbKind::OpenSet)) {
        LogWarn("concept: failed to parse opening set glb {}", glb_rel_path);
        return false;
    }
    open_set_converted_key_ = key_prefix;

    const json::Value* nodes = reader.Doc().Find("nodes");
    if (!nodes || !nodes->IsArray()) return false;
    const size_t node_count = nodes->Size();
    std::vector<int> parents(node_count, -1);
    for (size_t i = 0; i < node_count; ++i) {
        const json::Value* ch = nodes->At(i)->Find("children");
        for (size_t k = 0; ch && k < ch->Size(); ++k) {
            const size_t ci = static_cast<size_t>(ch->At(k)->number);
            if (ci < node_count) parents[ci] = static_cast<int>(i);
        }
    }
    std::vector<size_t> roots;
    if (const json::Value* scenes = reader.Doc().Find("scenes"); scenes && scenes->IsArray()) {
        const size_t si = static_cast<size_t>(std::max(0.0, reader.Doc().Number("scene", 0.0)));
        if (const json::Value* sc = scenes->At(si); sc && sc->Find("nodes")) {
            const json::Value* sn = sc->Find("nodes");
            for (size_t k = 0; k < sn->Size(); ++k) roots.push_back(static_cast<size_t>(sn->At(k)->number));
        }
    }
    if (roots.empty()) {
        for (size_t i = 0; i < node_count; ++i) {
            if (parents[i] < 0) roots.push_back(i);
        }
    }

    FmdlModel static_model;
    static_model.materials = reader.Materials();
    static_model.mesh.name = key_prefix + "_static";

    FmdlModel glow_model;
    glow_model.materials = reader.Materials();
    glow_model.mesh.name = key_prefix + "_glow";

    FmdlModel door2_haze_model;
    door2_haze_model.materials = reader.Materials();
    door2_haze_model.mesh.name = key_prefix + "_door2_haze";

    FmdlModel far_wall_model;
    far_wall_model.materials = reader.Materials();
    far_wall_model.mesh.name = key_prefix + "_far_wall";

    struct PendingDynamic {
        std::string name;
        glm::vec3 pos{0.0f};
        glm::vec3 rot_deg{0.0f};
        glm::vec3 scale{1.0f};
        bool visible = true;
        FmdlModel model;
    };
    std::vector<PendingDynamic> dynamics;
    std::vector<std::pair<std::string, std::pair<int, glm::mat4>>> haze_slices;
    std::vector<std::pair<std::string, std::vector<GeomTriangle>>> col_groups;

    auto is_no_shadow_node = [](std::string_view n) -> bool {
        return n.starts_with("Window1_Frame") || n.starts_with("Window1_Ext_") || n.starts_with("Window1_Glass") ||
               n.starts_with("Window1_Glow") || n.starts_with("Window1_LightShaft") || n.starts_with("Window1_Sill_Shards") ||
               n.starts_with("Draw") || n.starts_with("RightWall_Draw") || n.starts_with("Overhang_Draw") ||
               n.starts_with("FloorPaper_") || n.starts_with("FloorDecal_") || n.starts_with("Door1_Sign") || n.starts_with("HazePlane_") ||
               n.starts_with("Atmosphere_");
    };

    const bool has_set_1e = std::filesystem::exists(ResolveAssetPath(kSet1EGlbPath));
    auto is_open_corridor_shell = [](std::string_view n) -> bool {
        return n == "Corridor_Floor" || n == "Corridor_Ceiling" ||
               n == "Corridor_Wall_Left_Plaster" || n == "Corridor_Wall_Left_Wainscot" ||
               n == "Corridor_Wall_Right_Plaster" || n == "Corridor_Wall_Right_Wainscot" ||
               n == "ChairRail_Left" || n == "ChairRail_Right" ||
               n == "Skirting_Left" || n == "Skirting_Right";
    };

    auto walk = [&](auto&& self, size_t ni, const glm::mat4& parent_world) -> void {
        if (ni >= node_count) return;
        const json::Value& node = *nodes->At(ni);
        const std::string nname = node.String("name");
        glm::vec3 lpos(0.0f), lrot(0.0f), lscale(1.0f);
        const glm::mat4 local = reader.NodeLocalMatrix(node, &lpos, &lrot, &lscale);
        const glm::mat4 world = parent_world * local;

        if (nname.starts_with("COL_")) {
            if (const json::Value* m = node.Find("mesh")) {
                std::vector<GeomTriangle> tris;
                reader.ExtractCollisionTriangles(static_cast<int>(m->number), world, tris);
                if (has_set_1e && (nname == "COL_Corridor_Walls" || nname == "COL_Corridor_Floor" || nname == "COL_Corridor_Ceiling")) {
                    std::vector<GeomTriangle> clipped;
                    clipped.reserve(tris.size());
                    for (const auto& gt : tris) {
                        const float min_x = std::min({gt.a.x, gt.b.x, gt.c.x});
                        if (min_x >= 1.135f) {
                            clipped.push_back(gt);
                        } else {
                            ClipGeomTriZMax(gt.a, gt.b, gt.c, kSet1ENearSeamZ, clipped);
                        }
                    }
                    if (!clipped.empty()) col_groups.emplace_back(nname, std::move(clipped));
                } else if (nname == "COL_Corridor_Walls") {
                    std::vector<GeomTriangle> main_tris, far_tris;
                    main_tris.reserve(tris.size());
                    for (const auto& gt : tris) {
                        const float min_z = std::min({gt.a.z, gt.b.z, gt.c.z});
                        const float max_z = std::max({gt.a.z, gt.b.z, gt.c.z});
                        const float min_x = std::min({gt.a.x, gt.b.x, gt.c.x});
                        const float max_x = std::max({gt.a.x, gt.b.x, gt.c.x});
                        if (min_z >= 15.49f && ((max_x - min_x) > 0.50f || max_z >= 15.51f)) {
                            far_tris.push_back(gt);
                        } else {
                            main_tris.push_back(gt);
                        }
                    }
                    if (!main_tris.empty()) col_groups.emplace_back(nname, std::move(main_tris));
                    if (!far_tris.empty()) col_groups.emplace_back("COL_OpenSet_FarWall", std::move(far_tris));
                } else if (!tris.empty()) {
                    col_groups.emplace_back(nname, std::move(tris));
                }
            }
            return;
        }

        if (nname == "Door1_Leaf" || nname == "Door1_Frame" || nname == "Door2_Leaf" || nname == "Door2_Frame") return;

        if ((nname == "Prop_PinkBall" || nname == "Prop_YellowGreenBall") && node.Find("mesh")) {
            PendingDynamic pd;
            pd.name = (nname == "Prop_PinkBall") ? "purple_ball" : "green_ball";
            pd.pos = glm::vec3(world[3]);
            pd.rot_deg = lrot;
            pd.scale = lscale;
            pd.model.materials = reader.Materials();
            pd.model.mesh.name = key_prefix + "_prop_" + pd.name;
            reader.AppendMeshPrimitives(static_cast<int>(node.Find("mesh")->number), glm::mat4(1.0f), pd.model, 0, -1, 0u, 0);
            FinalizeBounds(pd.model);
            if (!pd.model.mesh.submeshes.empty()) dynamics.push_back(std::move(pd));
            return;
        }

        if (nname == "Corridor_Wall_Far" && node.Find("mesh")) {
            if (!has_set_1e) {
                reader.AppendMeshPrimitives(static_cast<int>(node.Find("mesh")->number), world, far_wall_model, 0, -1, 0u, 0);
            }
            return;
        }

        if (nname == "HazePlane_Door2_Threshold" && node.Find("mesh")) {
            reader.AppendMeshPrimitives(static_cast<int>(node.Find("mesh")->number), world, door2_haze_model, 0, -1, 0x120u, 0);
            return;
        }

        if (nname.starts_with("HazePlane_") && node.Find("mesh")) {
            if (world[3].z >= 3.6f && (!has_set_1e || world[3].z <= kSet1ENearSeamZ + 0.05f)) {
                haze_slices.emplace_back(nname, std::make_pair(static_cast<int>(node.Find("mesh")->number), world));
            }
            return;
        }

        if (const json::Value* m = node.Find("mesh")) {
            const int midx = static_cast<int>(m->number);
            const uint32_t xflags = is_no_shadow_node(nname) ? 0x100u : 0u;
            const int clip_mode = (has_set_1e && is_open_corridor_shell(nname)) ? 1 : 0;
            reader.AppendMeshPrimitives(midx, world, static_model, 0, -1, xflags, 1, clip_mode, kSet1ENearSeamZ);
            reader.AppendMeshPrimitives(midx, world, glow_model, 0, -1, xflags | 0x120u, 2, clip_mode, kSet1ENearSeamZ);
        }
        if (const json::Value* ch = node.Find("children")) {
            for (size_t k = 0; k < ch->Size(); ++k) {
                self(self, static_cast<size_t>(ch->At(k)->number), world);
            }
        }
    };

    for (size_t r : roots) {
        walk(walk, r, glm::mat4(1.0f));
    }

    std::sort(haze_slices.begin(), haze_slices.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    FmdlModel haze_model;
    haze_model.materials = reader.Materials();
    haze_model.mesh.name = key_prefix + "_haze";
    for (const auto& [hname, pair] : haze_slices) {
        reader.AppendMeshPrimitives(pair.first, pair.second, haze_model, 0, -1, 0x120u, 0);
    }

    FinalizeBounds(static_model);
    if (!static_model.mesh.submeshes.empty()) {
        if (const ModelEntry* entry = models_.Get(static_model.mesh.name, &static_model); entry && entry->mesh) {
            PropInstance st;
            st.name = "open_set_static";
            st.mesh = entry->mesh.get();
            st.visible = true;
            st.source_id = next_source_id_++;
            statics_.push_back(std::move(st));
        }
    }

    if (const GpuMesh* pt_frame = LoadLocalGlb("models/pt_door1_frame_v001.glb")) {
        auto add_frame = [&](const char* fname, glm::vec3 pos, glm::vec3 scale, glm::vec4 tint) {
            PropInstance f;
            f.name = fname;
            f.mesh = pt_frame;
            f.pos = pos;
            f.scale = scale;
            f.tint = tint;
            f.visible = true;
            f.source_id = next_source_id_++;
            statics_.push_back(std::move(f));
        };
        add_frame("pt_door1_frame", glm::vec3(1.100f, 0.0f, 1.7622f), glm::vec3(1.0f, 1.0f, 1.1805f),
                  glm::vec4(0.95f, 0.97f, 1.00f, 1.0f));
    }
    if (const GpuMesh* pt_d2_frame = LoadLocalGlb("models/pt_door2_frame_v005.glb")) {
        PropInstance f;
        f.name = "pt_door2_frame";
        f.mesh = pt_d2_frame;
        f.pos = glm::vec3(1.100f, 0.0f, 6.4200f);
        f.scale = glm::vec3(1.0f, 1.0f, 1.0000f);
        f.tint = glm::vec4(1.00f, 0.98f, 0.94f, 1.0f);
        f.visible = true;
        f.source_id = next_source_id_++;
        prop_by_name_[f.name] = props_.size();
        props_.push_back(std::move(f));
    }
    if (const GpuMesh* pt_white_leaf = LoadLocalGlb("models/pt_door1_white_v003.glb")) {
        PropInstance d1;
        d1.name = "pt_door1_leaf";
        d1.mesh = pt_white_leaf;
        d1.pos = glm::vec3(1.184f, 0.0f, 2.2344f);
        d1.scale = glm::vec3(1.0f, 1.0f, 1.1805f);
        d1.tint = glm::vec4(0.98f, 1.22f, 1.50f, 1.0f);
        d1.visible = true;
        d1.source_id = next_source_id_++;
        statics_.push_back(std::move(d1));
    }

    auto register_open_prop = [&](const std::string& pname, FmdlModel& mdl, glm::vec3 pos, glm::vec3 rot, glm::vec3 scale,
                                  bool visible, bool apply_glow_clip) {
        FinalizeBounds(mdl);
        if (mdl.mesh.submeshes.empty()) return;
        const ModelEntry* entry = models_.Get(mdl.mesh.name, &mdl);
        if (!entry || !entry->mesh) return;
        if (apply_glow_clip) {
            ApplyGlowClipFlags(models_.Textures(), *entry->mesh, mdl, reader);
        }
        PropInstance p;
        p.name = pname;
        p.mesh = entry->mesh.get();
        p.pos = pos;
        p.rot_deg = rot;
        p.scale = scale;
        p.visible = visible;
        p.rt_exclude = apply_glow_clip;
        p.source_id = next_source_id_++;
        prop_by_name_[p.name] = props_.size();
        props_.push_back(std::move(p));
    };

    register_open_prop("open_set_far_wall", far_wall_model, glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f), true, false);
    for (auto& pd : dynamics) {
        register_open_prop(pd.name, pd.model, pd.pos, pd.rot_deg, pd.scale, pd.visible, false);
    }
    register_open_prop("open_set_glow", glow_model, glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f), true, true);
    register_open_prop("open_set_haze", haze_model, glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f), true, true);
    register_open_prop("open_set_door2_haze", door2_haze_model, glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f), true, true);

    if (has_set_1e) {
        const glm::vec3 a(-2.5f, -0.2f, kSchoolThresholdZ), b(-2.5f, 3.5f, kSchoolThresholdZ);
        const glm::vec3 c(1.34f, 3.5f, kSchoolThresholdZ), d(1.34f, -0.2f, kSchoolThresholdZ);
        school_threshold_ = collision_.AddOwner("COL_SchoolThreshold");
        col_owners_["COL_SchoolThreshold"] = *school_threshold_;
        collision_.AddTriangles(std::vector<GeomTriangle>{{a, b, c}, {a, c, d}}, glm::mat4(1.0f), -1, *school_threshold_);
    }
    size_t open_col_tris = 0;
    for (const auto& [cname, tris] : col_groups) {
        const uint32_t owner_id = collision_.AddOwner(cname);
        col_owners_[cname] = owner_id;
        collision_.AddTriangles(tris, glm::mat4(1.0f), -1, owner_id);
        open_col_tris += tris.size();
        for (const auto& gt : tris) {
            surfaces_.push_back(SurfaceTriangle{gt.a, gt.b, gt.c, 0u});
        }
    }

    size_t open_lights = 0;
    if (const auto ltext = ReadTextFile(ResolveAssetPath(lights_rel_path))) {
        json::Value ldoc;
        std::string lerr;
        if (json::Parse(*ltext, ldoc, &lerr) && ldoc.IsObject()) {
            if (const json::Value* arr = ldoc.Find("lights"); arr && arr->IsArray()) {
                for (size_t i = 0; i < arr->Size(); ++i) {
                    const json::Value& e = *arr->At(i);
                    const std::string lname = e.String("name", std::format("open_light_{}", i));
                    const std::string ltype = e.String("type", "POINT");
                    const float energy_w = static_cast<float>(e.Number("energy_w", 0.0));
                    LightInstance l;
                    l.name = lname;
                    l.pos = ReadVec3(e.Find("pos_scene"), glm::vec3(0.0f));
                    glm::vec3 dir = ReadVec3(e.Find("dir_scene"), glm::vec3(0.0f, -1.0f, 0.0f));
                    if (glm::length(dir) < 1e-4f) {
                        const glm::vec3 tgt = ReadVec3(e.Find("target_scene"), l.pos + glm::vec3(0.0f, -1.0f, 0.0f));
                        dir = tgt - l.pos;
                    }
                    l.dir = glm::length(dir) > 1e-4f ? glm::normalize(dir) : glm::vec3(0.0f, -1.0f, 0.0f);
                    l.color = ReadVec3(e.Find("color_rgb"), glm::vec3(1.0f));
                    l.photometric = true;
                    l.temperature = 6500.0f;
                    l.lumen = energy_w * kOpenWattsToLumen;
                    l.inner_range = 0.20f;
                    l.exponent = 1.0f;
                    l.enabled = energy_w > 1e-4f;

                    float area_sz = 0.85f;
                    if (const json::Value* sz = e.Find("size"); sz && sz->Size() >= 2) {
                        area_sz = 0.5f * (static_cast<float>(sz->At(0)->number) + static_cast<float>(sz->At(1)->number));
                    } else if (e.Find("radius")) {
                        area_sz = static_cast<float>(e.Number("radius", 0.25));
                    }
                    l.light_size = std::clamp(area_sz * 0.78f, 0.18f, 1.80f);

                    if (ltype == "AREA" || ltype == "SPOT") {
                        l.type = LightType::Spot;
                        const float spread = static_cast<float>(e.Number("spread_deg", 120.0));
                        l.umbra_deg = std::clamp(spread * 1.18f, 65.0f, 162.0f);
                        l.penumbra_deg = std::clamp(spread * 0.58f, 32.0f, l.umbra_deg - 10.0f);
                        l.outer_range = 9.5f;
                        l.cast_shadow = (lname == "Light_Window1_DaylightKey");
                        if (lname == "Light_Window1_DaylightKey") {
                            l.outer_range = 4.95f;
                            l.umbra_deg = 90.0f;
                            l.penumbra_deg = 48.0f;
                            l.exponent = 1.15f;
                        } else if (lname == "Light_Window1_SkyBounce") {
                            l.outer_range = 7.2f;
                        } else if (lname == "Light_Window1_FloorBounce") {
                            l.lumen = energy_w * kOpenWattsToLumen * 1.9f;
                            l.umbra_deg = 165.0f;
                            l.penumbra_deg = 120.0f;
                            l.outer_range = 7.5f;
                        } else if (lname == "Light_Corridor_MidFill") {
                            l.lumen = energy_w * kOpenWattsToLumen * 1.05f;
                            l.outer_range = 8.2f;
                        } else if (lname == "Light_Corridor_FarGloom") {
                            l.lumen = energy_w * kOpenWattsToLumen * 1.35f;
                            l.outer_range = 11.5f;
                        }
                    } else {
                        l.type = LightType::Point;
                        l.outer_range = 5.5f;
                        l.cast_shadow = false;
                    }
                    l.id = next_lid++;
                    light_by_name_[l.name] = lights_.size();
                    lights_.push_back(std::move(l));
                    ++open_lights;
                }
            }
        } else {
            LogWarn("concept: failed to parse {}: {}", lights_rel_path, lerr);
        }
    } else {
        LogWarn("concept: missing open set lights file {}", lights_rel_path);
    }

    LogInfo("concept: loaded opening set {} (static_submeshes={}, glow_submeshes={}, haze_slices={}, col_owners={}, col_tris={}, lights={})",
            glb_rel_path, static_model.mesh.submeshes.size(), glow_model.mesh.submeshes.size(),
            haze_slices.size(), col_groups.size(), open_col_tris, open_lights);
    return !statics_.empty();
}

bool ConceptLoop::LoadSet1E(const std::string& glb_rel_path, uint64_t& next_lid) {
    const std::filesystem::path full = ResolveAssetPath(glb_rel_path);
    const auto bytes = ReadModelFile(full);
    if (!bytes) {
        LogWarn("concept: set_1e glb not found: {}", pt::os::PathToUtf8(full));
        return false;
    }
    const std::string key_prefix = std::format("/Assets/concept/set_1e_{:016x}", Fnv1a64(glb_rel_path));
    const bool need_tex = (set_1e_converted_key_ != key_prefix);

    EndSetGlbReader reader;
    if (!reader.Parse(*bytes, key_prefix, need_tex, SetGlbKind::Set1E)) {
        LogWarn("concept: failed to parse set_1e glb {}", glb_rel_path);
        return false;
    }
    set_1e_converted_key_ = key_prefix;

    const json::Value* nodes = reader.Doc().Find("nodes");
    if (!nodes || !nodes->IsArray()) return false;
    const size_t node_count = nodes->Size();
    std::vector<int> parents(node_count, -1);
    for (size_t i = 0; i < node_count; ++i) {
        const json::Value* ch = nodes->At(i)->Find("children");
        for (size_t k = 0; ch && k < ch->Size(); ++k) {
            const size_t ci = static_cast<size_t>(ch->At(k)->number);
            if (ci < node_count) parents[ci] = static_cast<int>(i);
        }
    }
    std::vector<size_t> roots;
    if (const json::Value* scenes = reader.Doc().Find("scenes"); scenes && scenes->IsArray()) {
        const size_t si = static_cast<size_t>(std::max(0.0, reader.Doc().Number("scene", 0.0)));
        if (const json::Value* sc = scenes->At(si); sc && sc->Find("nodes")) {
            const json::Value* sn = sc->Find("nodes");
            for (size_t k = 0; k < sn->Size(); ++k) roots.push_back(static_cast<size_t>(sn->At(k)->number));
        }
    }
    if (roots.empty()) {
        for (size_t i = 0; i < node_count; ++i) {
            if (parents[i] < 0) roots.push_back(i);
        }
    }

    FmdlModel static_model;
    static_model.materials = reader.Materials();
    static_model.mesh.name = key_prefix + "_static";

    FmdlModel lamp_glow_model;
    lamp_glow_model.materials = reader.Materials();
    lamp_glow_model.mesh.name = key_prefix + "_lamp_glow";

    FmdlModel lamp_halo_model;
    lamp_halo_model.materials = reader.Materials();
    lamp_halo_model.mesh.name = key_prefix + "_lamp_halo";

    FmdlModel toylamp_pink_model;
    toylamp_pink_model.materials = reader.Materials();
    toylamp_pink_model.mesh.name = key_prefix + "_toylamp_pink";

    FmdlModel toylamp_purple_model;
    toylamp_purple_model.materials = reader.Materials();
    toylamp_purple_model.mesh.name = key_prefix + "_toylamp_purple";

    FmdlModel welcome_letters_model;
    welcome_letters_model.materials = reader.Materials();
    welcome_letters_model.mesh.name = key_prefix + "_welcome_letters";

    FmdlModel extinguisher_model;
    extinguisher_model.materials = reader.Materials();
    extinguisher_model.mesh.name = key_prefix + "_extinguisher";

    FmdlModel pink_orb_halo_model;
    pink_orb_halo_model.materials = reader.Materials();
    pink_orb_halo_model.mesh.name = key_prefix + "_pink_orb_halo";

    FmdlModel floor_papers_model;
    floor_papers_model.materials = reader.Materials();
    floor_papers_model.mesh.name = key_prefix + "_floor_papers";

    std::vector<std::pair<std::string, std::vector<GeomTriangle>>> col_groups;

    auto is_no_shadow_1e = [](std::string_view n) -> bool {
        return n.starts_with("FloorPaper_1E_") || n == "Marks_1E" || n == "Door3_Plaque" || n.starts_with("WelcomeLetter_");
    };

    auto walk = [&](auto&& self, size_t ni, const glm::mat4& parent_world) -> void {
        if (ni >= node_count) return;
        const json::Value& node = *nodes->At(ni);
        const std::string nname = node.String("name");
        glm::vec3 lpos(0.0f), lrot(0.0f), lscale(1.0f);
        const glm::mat4 local = reader.NodeLocalMatrix(node, &lpos, &lrot, &lscale);
        const glm::mat4 world = parent_world * local;

        if (nname.starts_with("COL_")) {
            if (const json::Value* m = node.Find("mesh")) {
                std::vector<GeomTriangle> tris;
                reader.ExtractCollisionTriangles(static_cast<int>(m->number), world, tris);
                if (!tris.empty()) col_groups.emplace_back(nname, std::move(tris));
            }
            return;
        }

        if (const json::Value* m = node.Find("mesh")) {
            const int midx = static_cast<int>(m->number);
            if (nname == "GlowCard_1E_LampHalo") {
                reader.AppendMeshPrimitives(midx, world, lamp_halo_model, 0, -1, 0x120u, 0);
                return;
            }
            if (nname == "CeilingLamp_1E_Lantern") {
                reader.AppendMeshPrimitives(midx, world, static_model, 1, -1, 0x100u, 0);
                reader.AppendMeshPrimitives(midx, world, lamp_glow_model, 2, -1, 0x120u, 0);
                return;
            }
            if (nname.starts_with("ToyLamp_1E_PinkOrb")) {
                reader.AppendMeshPrimitives(midx, world, toylamp_pink_model, 0, -1, 0x100u, 1);
                return;
            }
            if (nname.starts_with("ToyLamp_1E_PurpleOrb")) {
                const glm::vec3 pivot(+0.580f, 0.0f, 15.700f);
                const glm::mat4 sw = glm::translate(glm::mat4(1.0f), pivot)
                                   * glm::scale(glm::mat4(1.0f), glm::vec3(0.60f))
                                   * glm::translate(glm::mat4(1.0f), -pivot) * world;
                reader.AppendMeshPrimitives(midx, sw, toylamp_purple_model, 0, -1, 0x100u, 1);
                return;
            }
            if (nname.starts_with("WelcomeLetter_")) {
                reader.AppendMeshPrimitives(midx, world, welcome_letters_model, 0, -1, 0x100u, 1);
                return;
            }
            if (nname.starts_with("FloorPaper_1E_")) {
                reader.AppendMeshPrimitives(midx, world, floor_papers_model, 0, -1, 0x100u, 1);
                return;
            }
            if (nname == "Prop_FireExtinguisher_1E" || nname == "Prop_FireExtinguisher_1E_Label") {
                const glm::vec3 pivot(-0.840f, 0.0f, 14.950f);
                const glm::mat4 ew = glm::translate(glm::mat4(1.0f), pivot)
                                   * glm::scale(glm::mat4(1.0f), glm::vec3(0.72f))
                                   * glm::translate(glm::mat4(1.0f), -pivot) * world;
                reader.AppendMeshPrimitives(midx, ew, extinguisher_model, 0, -1, 0x100u, 1);
                return;
            }
            glm::mat4 use_world = world;
            const uint32_t xflags = is_no_shadow_1e(nname) ? 0x100u : 0u;
            reader.AppendMeshPrimitives(midx, use_world, static_model, 0, -1, xflags, 1);
        }
        if (const json::Value* ch = node.Find("children")) {
            for (size_t k = 0; k < ch->Size(); ++k) {
                self(self, static_cast<size_t>(ch->At(k)->number), world);
            }
        }
    };

    for (size_t r : roots) {
        walk(walk, r, glm::mat4(1.0f));
    }

    FinalizeBounds(static_model);
    if (!static_model.mesh.submeshes.empty()) {
        if (const ModelEntry* entry = models_.Get(static_model.mesh.name, &static_model); entry && entry->mesh) {
            PropInstance st;
            st.name = "set_1e_static";
            st.mesh = entry->mesh.get();
            st.visible = true;
            st.source_id = next_source_id_++;
            statics_.push_back(std::move(st));
        }
    }

    if (const GpuMesh* pt_frame = LoadLocalGlb("models/pt_door_frame_v002.glb")) {
        PropInstance f;
        f.name = "pt_door3_frame";
        f.mesh = pt_frame;
        f.pos = glm::vec3(1.100f, 0.0f, 8.600f);
        f.scale = glm::vec3(1.0f);
        f.tint = glm::vec4(0.68f, 0.65f, 0.62f, 1.0f);
        f.visible = true;
        f.source_id = next_source_id_++;
        statics_.push_back(std::move(f));
    }
    if (const GpuMesh* pt_white_leaf = LoadLocalGlb("models/pt_door_white_v002.glb")) {
        PropInstance dl;
        dl.name = "pt_door3_leaf";
        dl.mesh = pt_white_leaf;
        dl.pos = glm::vec3(1.180f, 0.0f, 9.000f);
        dl.scale = glm::vec3(1.0f);
        dl.visible = true;
        dl.source_id = next_source_id_++;
        statics_.push_back(std::move(dl));
    }

    auto register_1e_prop = [&](const std::string& pname, FmdlModel& mdl, bool visible, bool apply_glow_clip) {
        FinalizeBounds(mdl);
        if (mdl.mesh.submeshes.empty()) return;
        const ModelEntry* entry = models_.Get(mdl.mesh.name, &mdl);
        if (!entry || !entry->mesh) return;
        if (apply_glow_clip) {
            ApplyGlowClipFlags(models_.Textures(), *entry->mesh, mdl, reader);
        }
        PropInstance p;
        p.name = pname;
        p.mesh = entry->mesh.get();
        p.visible = visible;
        p.source_id = next_source_id_++;
        prop_by_name_[p.name] = props_.size();
        props_.push_back(std::move(p));
    };
    uint32_t glow_mat_idx = UINT32_MAX;
    for (uint32_t mi = 0; mi < static_cast<uint32_t>(pink_orb_halo_model.materials.size()); ++mi) {
        if (pink_orb_halo_model.materials[mi].name == "Mat_1E_LampGlow") {
            FmdlMaterial& pink_mat = pink_orb_halo_model.materials[mi];
            for (auto& [k, v] : pink_mat.vectors) {
                if (k == "SelfColor") v = glm::vec4(1.00f, 0.08f, 0.88f, 0.94f);
                if (k == "SelfColorIntensity") v = glm::vec4(520.0f, 0.0f, 0.0f, 0.0f);
            }
            glow_mat_idx = mi;
            break;
        }
    }
    if (glow_mat_idx != UINT32_MAX) {
        auto append_orb_quad = [&](glm::vec3 center, float half_w, float half_h) {
            const uint32_t bv = static_cast<uint32_t>(pink_orb_halo_model.mesh.vertices.size());
            const uint32_t bi = static_cast<uint32_t>(pink_orb_halo_model.mesh.indices.size());
            auto mkv = [&](glm::vec3 p, float u, float v) {
                Vertex vt{};
                vt.position = p;
                vt.normal = glm::vec3(0.0f, 0.0f, -1.0f);
                vt.tangent = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);
                vt.uv0 = glm::vec2(u, v);
                vt.uv1 = vt.uv0;
                vt.color = glm::vec4(1.0f);
                return vt;
            };
            pink_orb_halo_model.mesh.vertices.push_back(mkv(center + glm::vec3(-half_w, -half_h, 0.0f), 0.0f, 0.0f));
            pink_orb_halo_model.mesh.vertices.push_back(mkv(center + glm::vec3( half_w, -half_h, 0.0f), 1.0f, 0.0f));
            pink_orb_halo_model.mesh.vertices.push_back(mkv(center + glm::vec3( half_w,  half_h, 0.0f), 1.0f, 1.0f));
            pink_orb_halo_model.mesh.vertices.push_back(mkv(center + glm::vec3(-half_w,  half_h, 0.0f), 0.0f, 1.0f));
            const uint32_t q[6] = {bv + 0, bv + 1, bv + 2, bv + 0, bv + 2, bv + 3};
            pink_orb_halo_model.mesh.indices.insert(pink_orb_halo_model.mesh.indices.end(), std::begin(q), std::end(q));
            SubMesh sm{};
            sm.first_index = bi;
            sm.index_count = 6u;
            sm.material = glow_mat_idx;
            pink_orb_halo_model.mesh.submeshes.push_back(sm);
            FmdlMeshInfo info{};
            info.material = glow_mat_idx;
            info.vertex_count = 4u;
            info.index_count = 6u;
            info.render_flags = 0x120u;
            pink_orb_halo_model.meshes.push_back(info);
        };
        append_orb_quad(glm::vec3(-0.440f, 0.275f, 15.560f), 0.25f, 0.22f);
        append_orb_quad(glm::vec3(-0.440f, 0.260f, 15.545f), 0.13f, 0.115f);
    }

    register_1e_prop("set_1e_lamp_glow", lamp_glow_model, false, false);
    register_1e_prop("set_1e_lamp_halo", lamp_halo_model, false, true);
    register_1e_prop("set_1e_toylamp_pink", toylamp_pink_model, false, false);
    register_1e_prop("set_1e_toylamp_purple", toylamp_purple_model, false, false);
    register_1e_prop("set_1e_pink_orb_halo", pink_orb_halo_model, false, true);
    register_1e_prop("set_1e_welcome_letters", welcome_letters_model, true, false);
    register_1e_prop("set_1e_extinguisher", extinguisher_model, true, false);
    register_1e_prop("set_1e_floor_papers", floor_papers_model, true, false);

    auto add_1e_point_light = [&](const char* lname, glm::vec3 pos, glm::vec3 col, float radius, float outer_range) {
        LightInstance l;
        l.name = lname;
        l.type = LightType::Point;
        l.pos = pos;
        l.dir = glm::vec3(0.0f, -1.0f, 0.0f);
        l.color = col;
        l.lumen = 0.0f;
        l.temperature = 6500.0f;
        l.light_size = radius;
        l.inner_range = 0.08f;
        l.outer_range = outer_range;
        l.exponent = 1.0f;
        l.cast_shadow = false;
        l.enabled = false;
        l.id = next_lid++;
        light_by_name_[l.name] = lights_.size();
        lights_.push_back(std::move(l));
    };
    add_1e_point_light("Light_1E_ToyLamp_PinkOrb",   glm::vec3(-0.440f, 0.220f, 15.660f), glm::vec3(1.00f, 0.72f, 0.94f), 0.06f, 1.25f);
    add_1e_point_light("Light_1E_ToyLamp_PurpleOrb", glm::vec3(+0.580f, 0.115f, 15.700f), glm::vec3(0.76f, 0.36f, 1.00f), 0.05f, 0.95f);

    size_t col_1e_tris = 0;
    for (const auto& [cname, tris] : col_groups) {
        const uint32_t owner_id = collision_.AddOwner(cname);
        col_owners_[cname] = owner_id;
        collision_.AddTriangles(tris, glm::mat4(1.0f), -1, owner_id);
        col_1e_tris += tris.size();
        for (const auto& gt : tris) {
            surfaces_.push_back(SurfaceTriangle{gt.a, gt.b, gt.c, 0u});
        }
    }

    LogInfo("concept: loaded Corridor 1E set {} (static={} tris, col={} tris)",
            glb_rel_path, static_model.mesh.indices.size() / 3, col_1e_tris);
    return true;
}

bool ConceptLoop::LoadSwarmDecals(const std::string& glb_rel_path) {
    const std::filesystem::path full = ResolveAssetPath(glb_rel_path);
    const auto bytes = ReadModelFile(full);
    if (!bytes) {
        return false;
    }
    const std::string key_prefix = std::format("/Assets/concept/swarm_decals_{:016x}", Fnv1a64(glb_rel_path));
    const bool need_textures = (swarm_decals_converted_key_ != key_prefix);
    EndSetGlbReader reader;
    if (!reader.Parse(*bytes, key_prefix, need_textures, SetGlbKind::Set1E)) {
        LogWarn("concept: failed to parse swarm decals GLB {}", glb_rel_path);
        return false;
    }
    swarm_decals_converted_key_ = key_prefix;

    const json::Value* nodes = reader.Doc().Find("nodes");
    if (!nodes || !nodes->IsArray()) return false;
    size_t loaded_nodes = 0;
    for (size_t ni = 0; ni < nodes->Size(); ++ni) {
        const json::Value& node = *nodes->At(ni);
        const std::string nname = node.String("name");
        const json::Value* m = node.Find("mesh");
        if (nname.empty() || !m) continue;
        FmdlModel mdl;
        mdl.mesh.name = key_prefix + "/" + nname;
        mdl.materials = reader.Materials();
        const glm::mat4 world = reader.NodeLocalMatrix(node);
        reader.AppendMeshPrimitives(static_cast<int>(m->number), world, mdl, 0, -1, 0x120u, 0);
        FinalizeBounds(mdl);
        if (mdl.mesh.submeshes.empty()) continue;
        const ModelEntry* entry = models_.Get(mdl.mesh.name, &mdl);
        if (!entry || !entry->mesh) continue;
        PropInstance p;
        p.name = nname;
        p.mesh = entry->mesh.get();
        p.visible = false;
        p.rt_exclude = true;
        p.source_id = next_source_id_++;
        if (auto it = prop_by_name_.find(p.name); it != prop_by_name_.end()) {
            props_[it->second] = std::move(p);
        } else {
            prop_by_name_[p.name] = props_.size();
            props_.push_back(std::move(p));
        }
        ++loaded_nodes;
    }
    LogInfo("concept: loaded swarm decals {} ({} clusters, rt_exclude=true)", glb_rel_path, loaded_nodes);
    return loaded_nodes > 0;
}

void ConceptLoop::LoadSwarm() {
    if (swarm_.Animals() > 0) return;
    const auto text = ReadTextFile(ResolveAssetPath(kSwarmPath));
    json::Value doc;
    std::string error;
    if (!text || !json::Parse(*text, doc, &error) || !doc.IsObject()) {
        LogWarn("concept: no hallway swarm {} {}", kSwarmPath, error);
        return;
    }
    const auto poses = ReadBinaryFile(ResolveAssetPath(JoinRelPath(kSwarmPath, doc.String("poses"))));
    const json::Value* models = doc.Find("models");
    if (!poses || !models || !models->IsArray() || models->Size() != 2) {
        LogWarn("concept: incomplete hallway swarm {}", kSwarmPath);
        return;
    }
    const json::Value* materials = doc.Find("materials");
    std::array<MeshData, 2> meshes;
    std::vector<SubMesh> parts;
    for (size_t i = 0; i < meshes.size(); ++i) {
        const std::string rel = JoinRelPath(kSwarmPath, models->At(i)->string);
        const auto bytes = ReadModelFile(ResolveAssetPath(rel));
        FmdlModel parsed;
        if (!bytes || !LoadGltfModel(*bytes, "/Assets/concept/swarm::" + rel, nullptr, parsed, &error) || parsed.mesh.submeshes.size() != 1) {
            LogWarn("concept: cannot read {} {}", rel, error);
            return;
        }
        const std::vector<std::string> names = CollectSubmeshMaterialNames(parsed);
        ApplyConceptMaterialPreUpload(parsed, materials, names);
        if (i == 0) {
            const ModelEntry* entry = models_.Get("/Assets/concept/swarm::" + rel, &parsed);
            if (!entry || !entry->mesh) return;
            ApplyConceptMaterialPostUpload(models_.Textures(), *entry->mesh, names, materials);
            parts = entry->mesh->submeshes;
        }
        meshes[i] = std::move(parsed.mesh);
        meshes[i].submeshes[0].material = parts[0].material;
        meshes[i].submeshes[0].pass = parts[0].pass;
        meshes[i].submeshes[0].double_sided = parts[0].double_sided;
        meshes[i].submeshes[0].shadow = parts[0].shadow;
        meshes[i].submeshes[0].shadow_double_sided = parts[0].shadow_double_sided;
    }
    const uint64_t first = next_source_id_;
    if (!swarm_.Load(*poses, std::move(meshes), models_.Scene(), first, &error)) {
        LogWarn("concept: hallway swarm: {}", error);
        for (auto& mesh : swarm_.TakeMeshes()) owned_dyn_meshes_.push_back(std::move(mesh));
        return;
    }
    next_source_id_ += swarm_.Animals();
    LogInfo("concept: hallway swarm: {} animals from {} performances", swarm_.Animals(), swarm_.Performances());
}

bool ConceptLoop::LoadToySet(const std::string& glb_rel_path, const std::string& lights_rel_path, uint64_t& next_lid) {
    SetToyPower(1.0f);
    toy_emitters_.clear();
    const std::filesystem::path full = ResolveAssetPath(glb_rel_path);
    const auto bytes = ReadModelFile(full);
    if (!bytes) {
        LogWarn("concept: toy set glb not found: {}", pt::os::PathToUtf8(full));
        return false;
    }
    const std::string key_prefix = std::format("/Assets/concept/toy_set_{:016x}", Fnv1a64(glb_rel_path));
    const bool need_tex = (toy_set_converted_key_ != key_prefix);

    EndSetGlbReader reader;
    if (!reader.Parse(*bytes, key_prefix, need_tex, SetGlbKind::ToySet)) {
        LogWarn("concept: failed to parse toy set glb {}", glb_rel_path);
        return false;
    }
    toy_set_converted_key_ = key_prefix;

    const json::Value* nodes = reader.Doc().Find("nodes");
    if (!nodes || !nodes->IsArray()) return false;
    const size_t node_count = nodes->Size();
    std::vector<int> parents(node_count, -1);
    for (size_t i = 0; i < node_count; ++i) {
        const json::Value* ch = nodes->At(i)->Find("children");
        for (size_t k = 0; ch && k < ch->Size(); ++k) {
            const size_t ci = static_cast<size_t>(ch->At(k)->number);
            if (ci < node_count) parents[ci] = static_cast<int>(i);
        }
    }
    std::vector<size_t> roots;
    if (const json::Value* scenes = reader.Doc().Find("scenes"); scenes && scenes->IsArray()) {
        const size_t si = static_cast<size_t>(std::max(0.0, reader.Doc().Number("scene", 0.0)));
        if (const json::Value* sc = scenes->At(si); sc && sc->Find("nodes")) {
            const json::Value* sn = sc->Find("nodes");
            for (size_t k = 0; k < sn->Size(); ++k) roots.push_back(static_cast<size_t>(sn->At(k)->number));
        }
    }
    if (roots.empty()) {
        for (size_t i = 0; i < node_count; ++i) {
            if (parents[i] < 0) roots.push_back(i);
        }
    }

    FmdlModel static_model;
    static_model.materials = reader.Materials();
    static_model.mesh.name = key_prefix + "_static";

    const auto track_emitters = [&](const GpuMesh& mesh) {
        for (const auto& sub : mesh.submeshes) {
            if (sub.kind != gpu::kKindConstant) continue;
            if (const auto* material = models_.Textures().Material(sub.material))
                toy_emitters_.try_emplace(sub.material, material->params.y);
        }
    };

    FmdlModel glow_static_model;
    glow_static_model.materials = reader.Materials();
    glow_static_model.mesh.name = key_prefix + "_glow_static";

    FmdlModel glow_1f1g_model;
    glow_1f1g_model.materials = reader.Materials();
    glow_1f1g_model.mesh.name = key_prefix + "_glow_1f1g";

    FmdlModel glow_1i_model;
    glow_1i_model.materials = reader.Materials();
    glow_1i_model.mesh.name = key_prefix + "_glow_1i";

    struct HazeEntry {
        float sort_x;
        int mesh_idx;
        glm::mat4 world;
    };
    std::vector<HazeEntry> haze_purple;
    std::vector<HazeEntry> haze_grey1i;

    struct PendingDynamic {
        std::string name;
        glm::vec3 pos{0.0f};
        glm::vec3 rot_deg{0.0f};
        glm::vec3 scale{1.0f};
        bool visible = true;
        FmdlModel model;
        std::vector<RigidPartAnim> limbs;
    };
    std::vector<PendingDynamic> dynamics;
    std::vector<std::pair<std::string, std::vector<GeomTriangle>>> col_groups;

    auto walk = [&](auto&& self, size_t ni, const glm::mat4& parent_world) -> void {
        if (ni >= node_count) return;
        const json::Value& node = *nodes->At(ni);
        const std::string nname = node.String("name");
        glm::vec3 lpos(0.0f), lrot(0.0f), lscale(1.0f);
        const glm::mat4 local = reader.NodeLocalMatrix(node, &lpos, &lrot, &lscale);
        const glm::mat4 world = parent_world * local;

        if (nname.starts_with("COL_")) {
            if (set_1e_loaded_ && nname == "COL_Prop_FireExtinguisher") return;
            if (const json::Value* m = node.Find("mesh")) {
                std::vector<GeomTriangle> tris;
                reader.ExtractCollisionTriangles(static_cast<int>(m->number), world, tris);
                if (!tris.empty()) col_groups.emplace_back(nname, std::move(tris));
            }
            return;
        }

        if (set_1e_loaded_) {
            if (nname.starts_with("Stub1E_") ||
                nname == "Frame_1E_FarLeft" || nname == "Frame_1E_FarRight" ||
                nname == "Prop_FireExtinguisher") {
                return;
            }
        } else {
            if (nname.starts_with("Stub1E_") && nname != "Stub1E_WelcomeArch") return;
        }
        if (nname == "Door_ToyCorridor_Pale") return;

        if (node.Find("mesh") && (nname.starts_with("Toy_DomeDoll_") || nname.starts_with("Toy_Robot_") ||
                                   nname.starts_with("Toy_Red") || nname.starts_with("Toy_UFO_"))) {
            PendingDynamic pd;
            pd.name = nname;
            pd.pos = glm::vec3(world[3]);
            pd.rot_deg = lrot;
            pd.scale = lscale;
            pd.model.materials = reader.Materials();
            pd.model.mesh.name = key_prefix + "_prop_" + pd.name;
            reader.AppendMeshPrimitives(static_cast<int>(node.Find("mesh")->number), glm::mat4(1.0f), pd.model, 0, -1, 0u, 0);
            if (nname == "Toy_Robot_1F") {
                int robot1_tin_mat = -1;
                int tin_chrome_mat = -1;
                for (int mi = 0; mi < static_cast<int>(pd.model.materials.size()); ++mi) {
                    if (pd.model.materials[mi].name == "Mat_Robot1_Tin") robot1_tin_mat = mi;
                    else if (pd.model.materials[mi].name == "Mat_TinChrome") tin_chrome_mat = mi;
                }
                if (robot1_tin_mat >= 0 && tin_chrome_mat >= 0) {
                    pd.model.materials[tin_chrome_mat] = pd.model.materials[robot1_tin_mat];
                }
            }
            if (const auto* children = node.Find("children")) {
                for (size_t k = 0; k < children->Size(); ++k) {
                    const auto idx = static_cast<size_t>(children->At(k)->number);
                    if (idx >= node_count) continue;
                    const auto& child = *nodes->At(idx);
                    const auto* mesh = child.Find("mesh");
                    const auto* track = child.Find("extras");
                    if (!mesh || !track || !track->Find("frames")) {
                        self(self, idx, world);
                        continue;
                    }
                    RigidPartAnim limb;
                    limb.name = child.String("name");
                    ReadRigidFrames(*track, limb);
                    if (!limb.FrameCount()) continue;
                    FmdlModel model;
                    model.materials = pd.model.materials;
                    model.mesh.name = pd.model.mesh.name + "_" + limb.name;
                    reader.AppendMeshPrimitives(static_cast<int>(mesh->number), glm::mat4(1.0f), model, 0, -1, 0u, 0);
                    FinalizeBounds(model);
                    if (model.mesh.submeshes.empty()) continue;
                    const auto* entry = models_.Get(model.mesh.name, &model);
                    if (!entry || !entry->mesh) continue;
                    limb.mesh = entry->mesh.get();
                    track_emitters(*limb.mesh);
                    limb.source_id = next_source_id_++;
                    pd.limbs.push_back(std::move(limb));
                }
            }
            FinalizeBounds(pd.model);
            if (!pd.model.mesh.submeshes.empty()) dynamics.push_back(std::move(pd));
            return;
        }

        if (node.Find("mesh")) {
            const int midx = static_cast<int>(node.Find("mesh")->number);
            if (nname == "Toy_PinkDoll_LightRing") {
                const auto board = glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(1, 0, 0));
                reader.AppendMeshPrimitives(midx, board, glow_1f1g_model, 0, -1, 0x120u, 0);
                return;
            }
            if (nname == "GlowCard_Robot1_MistFloor" || nname == "GlowCard_Robot1_MistHalo") {
                return;
            }
            if (nname == "GlowCard_Doorway1E_Spill") {
                return;
            }
            if (nname.starts_with("HazeCard_Purple_")) {
                return;
            }
            if (nname.starts_with("HazeCard_Grey1I_")) {
                haze_grey1i.push_back(HazeEntry{world[3].x, midx, world});
                return;
            }
            const uint32_t xflags = nname.starts_with("Decal_") ? 0x100u : 0u;
            glm::mat4 use_world = world;
            int clip_mode = 0;
            if (set_1e_loaded_ && (nname == "S2_CornerPier_1E2" || nname == "S2_Floor" || nname == "S2_Ceiling")) {
                clip_mode = 2;
            } else if (!set_1e_loaded_ && nname == "S2_Floor") {
                use_world = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.002f, 0.0f)) * world;
            }
            reader.AppendMeshPrimitives(midx, use_world, static_model, 0, -1, xflags, 1, clip_mode, kSet1EFarSeamZ);
            reader.AppendMeshPrimitives(midx, use_world, glow_static_model, 0, -1, xflags | 0x120u, 2, clip_mode, kSet1EFarSeamZ);
        }

        if (const json::Value* ch = node.Find("children")) {
            for (size_t k = 0; k < ch->Size(); ++k) {
                self(self, static_cast<size_t>(ch->At(k)->number), world);
            }
        }
    };

    for (size_t r : roots) {
        walk(walk, r, glm::mat4(1.0f));
    }

    std::sort(haze_purple.begin(), haze_purple.end(), [](const HazeEntry& a, const HazeEntry& b) { return a.sort_x < b.sort_x; });
    std::sort(haze_grey1i.begin(), haze_grey1i.end(), [](const HazeEntry& a, const HazeEntry& b) { return a.sort_x > b.sort_x; });

    FmdlModel haze_purple_model;
    haze_purple_model.materials = reader.Materials();
    haze_purple_model.mesh.name = key_prefix + "_haze_purple";
    auto append_mist_quad = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3, glm::vec3 nrm, uint32_t mat_idx) {
        const uint32_t base_v = static_cast<uint32_t>(haze_purple_model.mesh.vertices.size());
        const uint32_t base_i = static_cast<uint32_t>(haze_purple_model.mesh.indices.size());
        auto mkv = [&](glm::vec3 pos, float u, float v) {
            Vertex vt{};
            vt.position = pos;
            vt.normal = nrm;
            vt.tangent = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);
            vt.uv0 = glm::vec2(u, v);
            vt.uv1 = vt.uv0;
            vt.color = glm::vec4(1.0f);
            return vt;
        };
        haze_purple_model.mesh.vertices.push_back(mkv(p0, 0.0f, 0.0f));
        haze_purple_model.mesh.vertices.push_back(mkv(p1, 1.0f, 0.0f));
        haze_purple_model.mesh.vertices.push_back(mkv(p2, 1.0f, 1.0f));
        haze_purple_model.mesh.vertices.push_back(mkv(p3, 0.0f, 1.0f));
        const uint32_t quad[6] = {base_v + 0, base_v + 1, base_v + 2, base_v + 0, base_v + 2, base_v + 3};
        haze_purple_model.mesh.indices.insert(haze_purple_model.mesh.indices.end(), std::begin(quad), std::end(quad));
        SubMesh sm{};
        sm.first_index = base_i;
        sm.index_count = 6u;
        sm.material = mat_idx;
        haze_purple_model.mesh.submeshes.push_back(sm);
        FmdlMeshInfo info{};
        info.material = mat_idx;
        info.vertex_count = 4u;
        info.index_count = 6u;
        info.render_flags = 0x120u;
        haze_purple_model.meshes.push_back(info);
    };
    auto append_floor_mist_sheet = [&](float x0, float x1, float z0, float z1, float y_pos, uint32_t mat_idx) {
        append_mist_quad(glm::vec3(x0, y_pos, z0), glm::vec3(x1, y_pos, z0),
                         glm::vec3(x1, y_pos, z1), glm::vec3(x0, y_pos, z1),
                         glm::vec3(0.0f, 1.0f, 0.0f), mat_idx);
    };
    auto append_cross_cloud = [&](float cx, float cy, float cz, float half_w, float half_h, float yaw_deg, uint32_t mat_idx) {
        const float yr = glm::radians(yaw_deg);
        const glm::vec3 right(std::sin(yr), 0.0f, std::cos(yr));
        const glm::vec3 up(0.0f, 1.0f, 0.0f);
        const glm::vec3 nrm(std::cos(yr), 0.0f, -std::sin(yr));
        const float cos_y = std::max(std::abs(std::cos(yr)), 0.1f);
        const float max_hw = std::min(cz - 15.66f, 17.43f - cz) / cos_y;
        const float hw = std::clamp(half_w, 0.12f, std::max(0.12f, max_hw));
        const float hh = std::clamp(half_h, 0.08f, std::max(0.08f, cy - 0.025f));
        const glm::vec3 c(cx, cy, cz);
        append_mist_quad(c - right * hw - up * hh,
                         c + right * hw - up * hh,
                         c + right * hw + up * hh,
                         c - right * hw + up * hh,
                         nrm, mat_idx);
    };
    const uint32_t mv = reader.ToyFloorMistVioletMaterialIndex();
    const uint32_t mg = reader.ToyFloorMistGlowMaterialIndex();
    const uint32_t mc = reader.ToyFloorMistCyanMaterialIndex();
    const uint32_t mn = reader.ToyFloorMistGreenMaterialIndex();
    append_floor_mist_sheet(-6.80f, -2.90f, 15.65f, 17.44f, 0.03f, mv);
    append_floor_mist_sheet(-6.40f, -3.10f, 15.70f, 17.44f, 0.07f, mg);
    append_floor_mist_sheet(-5.40f, -3.10f, 16.05f, 17.44f, 0.12f, mv);
    append_floor_mist_sheet(-2.85f, -0.55f, 15.66f, 17.42f, 0.03f, mv);
    append_floor_mist_sheet(-2.65f, -0.75f, 15.75f, 17.38f, 0.09f, mc);
    append_cross_cloud(-6.60f, 0.34f, 16.55f, 0.88f, 0.32f,  0.0f, mv);
    append_cross_cloud(-5.85f, 0.24f, 16.65f, 0.85f, 0.24f,  4.0f, mv);
    append_cross_cloud(-5.35f, 0.22f, 15.96f, 0.42f, 0.20f,  6.0f, mn);
    append_cross_cloud(-5.08f, 0.26f, 16.96f, 0.50f, 0.24f, -5.0f, mg);
    append_cross_cloud(-4.80f, 0.22f, 16.45f, 0.86f, 0.22f,  3.0f, mv);
    append_cross_cloud(-4.40f, 0.25f, 16.92f, 0.58f, 0.25f, -4.0f, mg);
    append_cross_cloud(-4.25f, 0.24f, 16.25f, 0.62f, 0.23f,  5.0f, mv);
    append_cross_cloud(-3.90f, 0.28f, 16.82f, 0.68f, 0.27f, -6.0f, mg);
    append_cross_cloud(-3.65f, 0.24f, 16.50f, 0.84f, 0.24f,  4.0f, mv);
    append_cross_cloud(-3.35f, 0.30f, 16.95f, 0.56f, 0.28f, -5.0f, mg);
    append_cross_cloud(-3.15f, 0.22f, 16.40f, 0.78f, 0.21f,  3.0f, mv);
    append_cross_cloud(-2.45f, 0.24f, 16.62f, 0.52f, 0.22f,  8.0f, mn);
    append_cross_cloud(-2.15f, 0.48f, 16.76f, 0.68f, 0.44f, 12.0f, mg);
    append_cross_cloud(-1.95f, 0.52f, 16.65f, 0.65f, 0.46f, 16.0f, mg);
    append_cross_cloud(-1.72f, 0.32f, 16.58f, 0.64f, 0.30f, 18.0f, mc);
    append_cross_cloud(-1.45f, 0.28f, 16.42f, 0.68f, 0.26f, 15.0f, mv);
    append_cross_cloud(-1.12f, 0.24f, 16.55f, 0.72f, 0.23f, 10.0f, mc);

    FmdlModel haze_grey1i_model;
    haze_grey1i_model.materials = reader.Materials();
    haze_grey1i_model.mesh.name = key_prefix + "_haze_grey1i";
    for (const auto& h : haze_grey1i) {
        reader.AppendMeshPrimitives(h.mesh_idx, h.world, haze_grey1i_model, 0, -1, 0x120u, 0);
    }

    {
        const uint32_t seal_mat = static_cast<uint32_t>(static_model.materials.size());
        FmdlMaterial sm;
        sm.name = "Mat_ToyDoorwaySeal";
        sm.shader = "fox_3ddf_blin";
        sm.technique = "fox3DDF_Blin_NC";
        const std::string col_stem = key_prefix + "_toy_doorway_seal_srgb";
        const std::string srm_stem = key_prefix + "_toy_doorway_seal_srm";
        mods::RegisterGenerated(col_stem + ".png", EncodeSolidTga(glm::vec4(0.008f, 0.008f, 0.012f, 1.0f), true));
        mods::RegisterGenerated(srm_stem + ".png", EncodeSolidTga(glm::vec4(0.02f, 0.96f, 0.0f, 1.0f), false));
        sm.textures.emplace_back("Base_Tex_SRGB", col_stem);
        sm.textures.emplace_back("SpecularMap_Tex_LIN", srm_stem);
        static_model.materials.push_back(std::move(sm));
        auto add_seal_quad = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3, glm::vec3 nrm) {
            const uint32_t bv = static_cast<uint32_t>(static_model.mesh.vertices.size());
            const uint32_t bi = static_cast<uint32_t>(static_model.mesh.indices.size());
            auto mk = [&](glm::vec3 p, float u, float v) {
                Vertex vt{};
                vt.position = p;
                vt.normal = nrm;
                vt.tangent = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);
                vt.uv0 = glm::vec2(u, v);
                vt.uv1 = vt.uv0;
                vt.color = glm::vec4(1.0f);
                return vt;
            };
            static_model.mesh.vertices.push_back(mk(p0, 0.0f, 0.0f));
            static_model.mesh.vertices.push_back(mk(p1, 1.0f, 0.0f));
            static_model.mesh.vertices.push_back(mk(p2, 1.0f, 1.0f));
            static_model.mesh.vertices.push_back(mk(p3, 0.0f, 1.0f));
            const uint32_t q[6] = {bv + 0, bv + 1, bv + 2, bv + 0, bv + 2, bv + 3};
            static_model.mesh.indices.insert(static_model.mesh.indices.end(), std::begin(q), std::end(q));
            SubMesh sub{};
            sub.first_index = bi;
            sub.index_count = 6u;
            sub.material = seal_mat;
            static_model.mesh.submeshes.push_back(sub);
            FmdlMeshInfo info{};
            info.material = seal_mat;
            info.vertex_count = 4u;
            info.index_count = 6u;
            info.render_flags = 0x20u;
            static_model.meshes.push_back(info);
        };
        add_seal_quad({-10.80f, -0.05f, 15.53f}, {-8.00f, -0.05f, 15.53f},
                      {-8.00f,  3.12f, 15.53f}, {-10.80f, 3.12f, 15.53f}, {0.0f, 0.0f, 1.0f});
        add_seal_quad({-10.80f, 0.006f, 15.52f}, {-8.02f, 0.006f, 15.52f},
                      {-8.02f,  0.006f, 17.58f}, {-10.80f, 0.006f, 17.58f}, {0.0f, 1.0f, 0.0f});
        add_seal_quad({-10.80f, 3.065f, 15.52f}, {-8.02f, 3.065f, 15.52f},
                      {-8.02f,  3.065f, 17.58f}, {-10.80f, 3.065f, 17.58f}, {0.0f, -1.0f, 0.0f});
    }

    FinalizeBounds(static_model);
    if (!static_model.mesh.submeshes.empty()) {
        if (const ModelEntry* entry = models_.Get(static_model.mesh.name, &static_model); entry && entry->mesh) {
            PropInstance st;
            st.name = "toy_set_static";
            st.mesh = entry->mesh.get();
            st.visible = true;
            st.source_id = next_source_id_++;
            statics_.push_back(std::move(st));
        }
    }

    if (const GpuMesh* pt_frame = LoadLocalGlb("models/pt_door_frame_v002.glb")) {
        PropInstance f;
        f.name = "pt_toy_door_frame";
        f.mesh = pt_frame;
        f.pos = glm::vec3(-1.9839f, 0.0f, 17.5714f);
        f.rot_deg = glm::vec3(0.0f, -90.0f, 0.0f);
        f.scale = glm::vec3(1.0f, 1.0f, 1.1000f);
        f.visible = true;
        f.source_id = next_source_id_++;
        statics_.push_back(std::move(f));
    }
    if (const GpuMesh* pt_white_leaf = LoadLocalGlb("models/pt_door_white_v002.glb")) {
        PropInstance dl;
        dl.name = "pt_toy_door_leaf";
        dl.mesh = pt_white_leaf;
        dl.pos = glm::vec3(-2.4239f, 0.0f, 17.6450f);
        dl.rot_deg = glm::vec3(0.0f, -90.0f, 0.0f);
        dl.scale = glm::vec3(1.0f, 1.0f, 1.1000f);
        dl.visible = true;
        dl.source_id = next_source_id_++;
        statics_.push_back(std::move(dl));
    }

    auto register_toy_prop = [&](const std::string& pname, FmdlModel& mdl, glm::vec3 pos, glm::vec3 rot, glm::vec3 scale,
                                 bool visible, bool apply_glow_clip) {
        FinalizeBounds(mdl);
        if (mdl.mesh.submeshes.empty()) return;
        const ModelEntry* entry = models_.Get(mdl.mesh.name, &mdl);
        if (!entry || !entry->mesh) return;
        if (apply_glow_clip) {
            ApplyGlowClipFlags(models_.Textures(), *entry->mesh, mdl, reader);
        }
        PropInstance p;
        p.name = pname;
        p.mesh = entry->mesh.get();
        p.pos = pos;
        p.rot_deg = rot;
        p.scale = scale;
        p.visible = visible;
        p.rt_exclude = apply_glow_clip;
        p.source_id = next_source_id_++;
        prop_by_name_[p.name] = props_.size();
        props_.push_back(std::move(p));
    };

    for (auto& pd : dynamics) {
        register_toy_prop(pd.name, pd.model, pd.pos, pd.rot_deg, pd.scale, pd.visible, false);
        if (auto it = prop_by_name_.find(pd.name); it != prop_by_name_.end())
            track_emitters(*props_[it->second].mesh);
        if (!pd.limbs.empty() && prop_by_name_.contains(pd.name)) {
            auto& toy = props_[prop_by_name_.at(pd.name)];
            toy.rigid_parts = std::move(pd.limbs);
            for (const auto& limb : toy.rigid_parts) {
                toy.anim_frame_count = std::max(toy.anim_frame_count, limb.FrameCount());
            }
        }
    }
    register_toy_prop("toy_set_glow_static", glow_static_model, glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f), true, true);
    register_toy_prop("toy_set_glow_1f1g", glow_1f1g_model, glm::vec3(-1.8654f, 0.004f, 16.1282f),
                      glm::vec3(0.0f, 71.5f, 0.0f), glm::vec3(1.0f), true, true);
    register_toy_prop("toy_set_haze_purple", haze_purple_model, glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f), true, true);
    register_toy_prop("toy_set_glow_1i", glow_1i_model, glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f), false, true);
    register_toy_prop("toy_set_haze_grey1i", haze_grey1i_model, glm::vec3(0.0f), glm::vec3(0.0f), glm::vec3(1.0f), false, true);

    toy_edge_.reset();
    size_t toy_col_tris = 0;
    for (const auto& [cname, tris] : col_groups) {
        const uint32_t owner_id = collision_.AddOwner(cname);
        col_owners_[cname] = owner_id;
        collision_.AddTriangles(tris, glm::mat4(1.0f), -1, owner_id);
        toy_col_tris += tris.size();
        if (cname == "COL_S2_ToyEdge" && !tris.empty()) {
            const auto& a = tris.front().a;
            toy_edge_ = ToyEdge{a.x, a.z, a.z};
            for (const auto& tri : tris) {
                toy_edge_->min_z = std::min({toy_edge_->min_z, tri.a.z, tri.b.z, tri.c.z});
                toy_edge_->max_z = std::max({toy_edge_->max_z, tri.a.z, tri.b.z, tri.c.z});
            }
        }
        for (const auto& gt : tris) {
            surfaces_.push_back(SurfaceTriangle{gt.a, gt.b, gt.c, 0u});
        }
    }

    size_t toy_lights = 0;
    if (const auto ltext = ReadTextFile(ResolveAssetPath(lights_rel_path))) {
        json::Value ldoc;
        std::string lerr;
        if (json::Parse(*ltext, ldoc, &lerr) && ldoc.IsObject()) {
            if (const json::Value* arr = ldoc.Find("lights"); arr && arr->IsArray()) {
                for (size_t i = 0; i < arr->Size(); ++i) {
                    const json::Value& e = *arr->At(i);
                    const std::string lname = e.String("name", std::format("toy_light_{}", i));
                    const std::string ltype = e.String("type", "POINT");
                    const float energy_w = static_cast<float>(e.Number("energy_w", 0.0));
                    LightInstance l;
                    l.name = lname;
                    l.pos = ReadVec3(e.Find("pos_scene"), glm::vec3(0.0f));
                    glm::vec3 dir = ReadVec3(e.Find("dir_scene"), glm::vec3(0.0f, -1.0f, 0.0f));
                    l.dir = glm::length(dir) > 1e-4f ? glm::normalize(dir) : glm::vec3(0.0f, -1.0f, 0.0f);
                    l.color = ReadVec3(e.Find("color_rgb"), glm::vec3(1.0f));
                    l.photometric = true;
                    l.temperature = 6500.0f;
                    l.inner_range = 0.12f;
                    l.exponent = 1.0f;
                    l.enabled = energy_w > 1e-4f;

                    if (ltype == "SPOT") {
                        l.type = LightType::Spot;
                        const float spot_deg = static_cast<float>(e.Number("spot_size_deg", 92.0));
                        l.umbra_deg = std::clamp(spot_deg, 30.0f, 145.0f);
                        l.penumbra_deg = std::clamp(spot_deg * 0.45f, 14.0f, l.umbra_deg - 8.0f);
                        l.outer_range = 6.5f;
                        l.light_size = (lname == "Light_1G_WarmFlash_Spot") ? 0.32f : 0.65f;
                        l.lumen = energy_w * 2.4f;
                        l.cast_shadow = true;
                    } else if (ltype == "AREA") {
                        l.type = LightType::Spot;
                        float area_sz = 1.6f;
                        if (const json::Value* sz = e.Find("size"); sz && sz->Size() >= 2) {
                            area_sz = 0.5f * (static_cast<float>(sz->At(0)->number) + static_cast<float>(sz->At(1)->number));
                        }
                        l.light_size = std::clamp(area_sz * 0.65f, 0.25f, 1.80f);
                        l.umbra_deg = 152.0f;
                        l.penumbra_deg = 85.0f;
                        l.outer_range = std::clamp(area_sz * 3.8f, 5.5f, 11.0f);
                        l.lumen = energy_w * kToyAreaWattsToLumen;
                        l.cast_shadow = false;
                    } else {
                        l.type = LightType::Point;
                        const float rad = static_cast<float>(e.Number("radius", 0.06));
                        l.light_size = std::clamp(rad * 1.4f, 0.05f, 0.25f);
                        const bool is_1g_toy = (lname.find("Light_Toy_1G_") != std::string::npos);
                        const bool is_big_toy = (lname.find("Robot") != std::string::npos || lname.find("UFO") != std::string::npos);
                        l.outer_range = is_1g_toy ? (is_big_toy ? 2.40f : 1.85f) : (is_big_toy ? 4.8f : 4.2f);
                        l.lumen = energy_w * kToyPointWattsToLumen;
                        l.cast_shadow = false;
                    }
                    l.id = next_lid++;
                    light_by_name_[l.name] = lights_.size();
                    lights_.push_back(std::move(l));
                    ++toy_lights;
                }
            }
        } else {
            LogWarn("concept: failed to parse {}: {}", lights_rel_path, lerr);
        }
    } else {
        LogWarn("concept: missing toy set lights file {}", lights_rel_path);
    }

    LightInstance projector;
    projector.name = "Light_Toy_1F_Projector";
    projector.type = LightType::Spot;
    projector.photometric = true;
    projector.temperature = 5200.0f;
    projector.inner_range = 0.035f;
    projector.outer_range = 1.42f;
    projector.umbra_deg = 27.0f;
    projector.penumbra_deg = 11.0f;
    projector.exponent = 1.0f;
    projector.light_size = 0.025f;
    projector.cast_shadow = false;
    projector.enabled = false;
    projector.id = next_lid++;
    light_by_name_[projector.name] = lights_.size();
    lights_.push_back(std::move(projector));
    ++toy_lights;

    LogInfo("concept: loaded toy set {} (static_submeshes={}, glow_1f1g={}, haze_purple={}, haze_grey1i={}, dynamics={}, col_owners={}, col_tris={}, lights={}, emitters={})",
            glb_rel_path, static_model.mesh.submeshes.size(), glow_1f1g_model.mesh.submeshes.size(),
            haze_purple.size(), haze_grey1i.size(), dynamics.size(), col_groups.size(), toy_col_tris, toy_lights, toy_emitters_.size());
    return true;
}

bool ConceptLoop::LoadEndSet(const std::string& glb_rel_path) {
    if (end_section_.ready && end_section_.key == glb_rel_path) {
        struct OldSectionGarbage {
            std::vector<PropInstance> statics;
            std::vector<PropInstance> props;
            std::unordered_map<std::string, size_t> prop_by_name;
            std::vector<LightInstance> lights;
            std::unordered_map<std::string, size_t> light_by_name;
            std::vector<SurfaceTriangle> surfaces;
            std::unordered_map<std::string, uint32_t> col_owners;
        };
        auto old_sec = std::make_shared<OldSectionGarbage>();
        old_sec->statics = std::move(statics_);
        old_sec->props = std::move(props_);
        old_sec->prop_by_name = std::move(prop_by_name_);
        old_sec->lights = std::move(lights_);
        old_sec->light_by_name = std::move(light_by_name_);
        old_sec->surfaces = std::move(surfaces_);
        old_sec->col_owners = std::move(col_owners_);
        std::thread([old_sec = std::move(old_sec)]() mutable { old_sec.reset(); }).detach();

        statics_ = end_section_.statics;
        props_ = end_section_.props;
        prop_by_name_ = end_section_.prop_by_name;
        lights_ = end_section_.lights;
        light_by_name_ = end_section_.light_by_name;
        surfaces_ = end_section_.surfaces;
        col_owners_ = end_section_.col_owners;
        ambient_center_ = end_section_.ambient_center;
        ambient_size_ = end_section_.ambient_size;
        lighting_row_ = end_section_.lighting_row;
        for (auto& [cname, cid] : col_owners_) {
            end_collision_.SetOwnerActive(cid, true);
        }
        bloom_override_ = true;
        bloom_weight_ = 1.35f;
        bloom_extraction_ = 1.65f;
        bloom_size_ = 2.05f;
        end_set_active_ = true;
        LogInfo("concept: activated preloaded end set {} ({} static, {} props)", glb_rel_path, statics_.size(), props_.size());
        return !statics_.empty();
    }
    if (IsPreloadWorkerRunning()) {
        CancelAsyncPreload();
    }

    const std::filesystem::path full = ResolveAssetPath(glb_rel_path);
    const auto bytes = ReadModelFile(full);
    if (!bytes) {
        LogWarn("concept: missing end set glb {}", pt::os::PathToUtf8(full));
        return false;
    }
    const std::string key_prefix = std::format("/Assets/concept/end_set_{:016x}", Fnv1a64(glb_rel_path));
    const bool need_tex = (end_set_converted_key_ != key_prefix);

    EndSetGlbReader reader;
    if (!reader.Parse(*bytes, key_prefix, need_tex)) {
        LogWarn("concept: failed to parse end set glb {}", glb_rel_path);
        return false;
    }
    end_set_converted_key_ = key_prefix;

    const json::Value* nodes = reader.Doc().Find("nodes");
    if (!nodes || !nodes->IsArray()) return false;
    const size_t node_count = nodes->Size();
    std::vector<int> parents(node_count, -1);
    for (size_t i = 0; i < node_count; ++i) {
        const json::Value* ch = nodes->At(i)->Find("children");
        for (size_t k = 0; ch && k < ch->Size(); ++k) {
            const size_t ci = static_cast<size_t>(ch->At(k)->number);
            if (ci < node_count) parents[ci] = static_cast<int>(i);
        }
    }
    std::vector<size_t> roots;
    if (const json::Value* scenes = reader.Doc().Find("scenes"); scenes && scenes->IsArray()) {
        const size_t si = static_cast<size_t>(std::max(0.0, reader.Doc().Number("scene", 0.0)));
        if (const json::Value* sc = scenes->At(si); sc && sc->Find("nodes")) {
            const json::Value* sn = sc->Find("nodes");
            for (size_t k = 0; k < sn->Size(); ++k) roots.push_back(static_cast<size_t>(sn->At(k)->number));
        }
    }
    if (roots.empty()) {
        for (size_t i = 0; i < node_count; ++i) {
            if (parents[i] < 0) roots.push_back(i);
        }
    }

    statics_.clear();
    props_.clear();
    prop_by_name_.clear();
    lights_.clear();
    light_by_name_.clear();
    end_collision_.Clear();
    surfaces_.clear();
    col_owners_.clear();

    static const std::unordered_set<std::string> kDynamicRoots = {
        "FlyingDoor", "WallDoor", "LandingWallInset", "Doorway_Broken", "BasementDoor", "Corridor_Door_WestOpen1", "Corridor_Door_WestOpen2",
        "Corridor_Door_WestMid",
        "ExhaustFan_Blades_L", "ExhaustFan_Blades_C", "ExhaustFan_Blades_R",
        "ExhaustFan_HazeCard_Bar", "ExhaustFan_Throw_W", "ExhaustFan_Throw_E", "ExhaustFan_Slats",
    };

    FmdlModel static_model;
    static_model.materials = reader.Materials();
    static_model.mesh.name = key_prefix + "_static";

    struct PendingDynamic {
        std::string name;
        glm::vec3 pos{0.0f};
        glm::vec3 rot_deg{0.0f};
        glm::vec3 scale{1.0f};
        bool visible = true;
        FmdlModel model;
    };
    std::vector<PendingDynamic> dynamics;
    std::vector<std::pair<std::string, std::vector<GeomTriangle>>> col_groups;

    auto append_subtree_local = [&](auto&& self, size_t ni, const glm::mat4& local_mat, FmdlModel& dst) -> void {
        if (ni >= node_count) return;
        const json::Value& node = *nodes->At(ni);
        const std::string nname = node.String("name");
        if (nname.starts_with("COL_")) return;
        if (const json::Value* m = node.Find("mesh")) {
            reader.AppendMeshPrimitives(static_cast<int>(m->number), local_mat, dst, 0, -1);
        }
        if (const json::Value* ch = node.Find("children")) {
            for (size_t k = 0; k < ch->Size(); ++k) {
                const size_t ci = static_cast<size_t>(ch->At(k)->number);
                if (ci < node_count) {
                    self(self, ci, local_mat * reader.NodeLocalMatrix(*nodes->At(ci)), dst);
                }
            }
        }
    };

    auto walk = [&](auto&& self, size_t ni, const glm::mat4& parent_world) -> void {
        if (ni >= node_count) return;
        const json::Value& node = *nodes->At(ni);
        const std::string nname = node.String("name");
        glm::vec3 lpos(0.0f), lrot(0.0f), lscale(1.0f);
        const glm::mat4 local = reader.NodeLocalMatrix(node, &lpos, &lrot, &lscale);
        const glm::mat4 world = parent_world * local;

        if (nname.starts_with("COL_")) {
            if (const json::Value* m = node.Find("mesh")) {
                std::vector<GeomTriangle> tris;
                reader.ExtractCollisionTriangles(static_cast<int>(m->number), world, tris);
                if (!tris.empty()) col_groups.emplace_back(nname, std::move(tris));
            }
            return;
        }

        if (kDynamicRoots.contains(nname)) {
            PendingDynamic pd;
            pd.name = nname;
            pd.pos = lpos;
            pd.rot_deg = lrot;
            pd.scale = lscale;
            pd.model.materials = reader.Materials();
            pd.model.mesh.name = key_prefix + "_prop_" + nname;
            append_subtree_local(append_subtree_local, ni, glm::mat4(1.0f), pd.model);
            FinalizeBounds(pd.model);
            if (!pd.model.mesh.submeshes.empty()) {
                dynamics.push_back(std::move(pd));
            }
            return;
        }

        if (nname.starts_with("Lamp_Corridor_") && node.Find("mesh")) {
            const int midx = static_cast<int>(node.Find("mesh")->number);
            PendingDynamic housing;
            housing.name = nname + "_Housing";
            housing.visible = true;
            housing.model.materials = reader.Materials();
            housing.model.mesh.name = key_prefix + "_prop_" + housing.name;
            reader.AppendMeshPrimitives(midx, world, housing.model, 1, -1);
            FinalizeBounds(housing.model);
            if (!housing.model.mesh.submeshes.empty()) {
                dynamics.push_back(std::move(housing));
            }
            PendingDynamic lit;
            lit.name = nname + "_Glass";
            lit.visible = true;
            lit.model.materials = reader.Materials();
            lit.model.mesh.name = key_prefix + "_prop_" + lit.name;
            reader.AppendMeshPrimitives(midx, world, lit.model, 2, -1);
            FinalizeBounds(lit.model);
            if (!lit.model.mesh.submeshes.empty()) {
                dynamics.push_back(std::move(lit));
            }
            PendingDynamic off;
            off.name = nname + "_Glass_Off";
            off.visible = false;
            off.model.materials = reader.Materials();
            off.model.mesh.name = key_prefix + "_prop_" + off.name;
            reader.AppendMeshPrimitives(midx, world, off.model, 2, static_cast<int32_t>(reader.LampOffMaterialIndex()));
            FinalizeBounds(off.model);
            if (!off.model.mesh.submeshes.empty()) {
                dynamics.push_back(std::move(off));
            }
            return;
        }

        if (nname.starts_with("ExhaustFan_Housing_") && node.Find("mesh")) {
            const int midx = static_cast<int>(node.Find("mesh")->number);
            PendingDynamic bright;
            bright.name = nname;
            bright.visible = true;
            bright.model.materials = reader.Materials();
            bright.model.mesh.name = key_prefix + "_prop_" + bright.name;
            reader.AppendMeshPrimitives(midx, world, bright.model, 0, -1);
            FinalizeBounds(bright.model);
            if (!bright.model.mesh.submeshes.empty()) {
                dynamics.insert(dynamics.begin(), std::move(bright));
            }
            PendingDynamic dim;
            dim.name = nname + "_Dim";
            dim.visible = false;
            dim.model.materials = reader.Materials();
            dim.model.mesh.name = key_prefix + "_prop_" + dim.name;
            reader.AppendMeshPrimitives(midx, world, dim.model, 0, static_cast<int32_t>(reader.FanDimMaterialIndex()));
            FinalizeBounds(dim.model);
            if (!dim.model.mesh.submeshes.empty()) {
                dynamics.push_back(std::move(dim));
            }
            return;
        }

        if (const json::Value* m = node.Find("mesh")) {
            reader.AppendMeshPrimitives(static_cast<int>(m->number), world, static_model, 0, -1);
        }
        if (const json::Value* ch = node.Find("children")) {
            for (size_t k = 0; k < ch->Size(); ++k) {
                self(self, static_cast<size_t>(ch->At(k)->number), world);
            }
        }
    };

    for (size_t r : roots) {
        walk(walk, r, glm::mat4(1.0f));
    }

    {
        const uint32_t seal_mat = static_cast<uint32_t>(static_model.materials.size());
        FmdlMaterial sm;
        sm.name = "Mat_StairDoorSeal";
        sm.shader = "fox_3ddf_blin";
        sm.technique = "fox3DDF_Blin_NC";
        const std::string col_stem = key_prefix + "_stair_door_seal_srgb";
        const std::string srm_stem = key_prefix + "_stair_door_seal_srm";
        mods::RegisterGenerated(col_stem + ".png", EncodeSolidTga(glm::vec4(0.030f, 0.028f, 0.026f, 1.0f), true));
        mods::RegisterGenerated(srm_stem + ".png", EncodeSolidTga(glm::vec4(0.02f, 0.94f, 0.0f, 1.0f), false));
        sm.textures.emplace_back("Base_Tex_SRGB", col_stem);
        sm.textures.emplace_back("SpecularMap_Tex_LIN", srm_stem);
        static_model.materials.push_back(std::move(sm));
        auto add_end_seal = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3, glm::vec3 nrm) {
            const uint32_t bv = static_cast<uint32_t>(static_model.mesh.vertices.size());
            const uint32_t bi = static_cast<uint32_t>(static_model.mesh.indices.size());
            auto mk = [&](glm::vec3 p, float u, float v) {
                Vertex vt{};
                vt.position = p;
                vt.normal = nrm;
                vt.tangent = glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
                vt.uv0 = glm::vec2(u, v);
                vt.uv1 = vt.uv0;
                vt.color = glm::vec4(1.0f);
                return vt;
            };
            static_model.mesh.vertices.push_back(mk(p0, 0.0f, 0.0f));
            static_model.mesh.vertices.push_back(mk(p1, 1.0f, 0.0f));
            static_model.mesh.vertices.push_back(mk(p2, 1.0f, 1.0f));
            static_model.mesh.vertices.push_back(mk(p3, 0.0f, 1.0f));
            const uint32_t q[6] = {bv + 0, bv + 1, bv + 2, bv + 0, bv + 2, bv + 3};
            static_model.mesh.indices.insert(static_model.mesh.indices.end(), std::begin(q), std::end(q));
            SubMesh sub{};
            sub.first_index = bi;
            sub.index_count = 6u;
            sub.material = seal_mat;
            static_model.mesh.submeshes.push_back(sub);
            FmdlMeshInfo info{};
            info.material = seal_mat;
            info.vertex_count = 4u;
            info.index_count = 6u;
            info.render_flags = 0x20u;
            static_model.meshes.push_back(info);
        };
        add_end_seal({1.02f, 2.02f, -22.05f}, {1.02f, 2.02f, -20.15f},
                     {1.02f, 2.75f, -20.15f}, {1.02f, 2.75f, -22.05f}, {1.0f, 0.0f, 0.0f});
        add_end_seal({1.00f, 0.00f, -21.14f}, {1.20f, 0.00f, -21.14f},
                     {1.20f, 2.75f, -21.14f}, {1.00f, 2.75f, -21.14f}, {0.0f, 0.0f, 1.0f});
        add_end_seal({1.00f, 0.00f, -20.26f}, {1.20f, 0.00f, -20.26f},
                     {1.20f, 2.75f, -20.26f}, {1.00f, 2.75f, -20.26f}, {0.0f, 0.0f, -1.0f});
        add_end_seal({1.00f, 2.04f, -21.16f}, {1.20f, 2.04f, -21.16f},
                     {1.20f, 2.04f, -20.24f}, {1.00f, 2.04f, -20.24f}, {0.0f, -1.0f, 0.0f});
    }

    FinalizeBounds(static_model);
    if (!static_model.mesh.submeshes.empty()) {
        const ModelEntry* entry = models_.Get(static_model.mesh.name, &static_model);
        if (entry && entry->mesh) {
            ApplyGlowClipFlags(models_.Textures(), *entry->mesh, static_model, reader);
            PropInstance st;
            st.name = "end_set_static";
            st.mesh = entry->mesh.get();
            st.visible = true;
            st.source_id = next_source_id_++;
            statics_.push_back(std::move(st));
        }
    }

    for (auto& pd : dynamics) {
        const ModelEntry* entry = models_.Get(pd.model.mesh.name, &pd.model);
        if (!entry || !entry->mesh) continue;
        ApplyGlowClipFlags(models_.Textures(), *entry->mesh, pd.model, reader);
        PropInstance p;
        p.name = pd.name;
        p.mesh = entry->mesh.get();
        p.pos = pd.pos;
        p.rot_deg = pd.rot_deg;
        p.scale = pd.scale;
        p.visible = pd.visible;
        if (pd.name == "ExhaustFan_HazeCard_Bar") {
            p.rt_exclude = true;
        }
        p.source_id = next_source_id_++;
        prop_by_name_[p.name] = props_.size();
        props_.push_back(std::move(p));
    }

    auto register_smoke_cards = [&](const std::string& pname, uint32_t mat_idx, glm::vec3 origin, bool visible, float alpha,
                                    const std::vector<std::pair<glm::vec3, glm::vec3>>& cards_center_half_size_yaw_deg) {
        FmdlModel sm;
        sm.materials = reader.Materials();
        sm.mesh.name = key_prefix + "_smoke_" + pname;
        for (const auto& [ctr, wha] : cards_center_half_size_yaw_deg) {
            const float hw = wha.x;
            const float hh = wha.y;
            const float yaw = glm::radians(wha.z);
            const glm::vec3 right(std::cos(yaw), 0.0f, -std::sin(yaw));
            const glm::vec3 up(0.0f, 1.0f, 0.0f);
            const glm::vec3 fwd(std::sin(yaw), 0.0f, std::cos(yaw));
            const uint32_t base_v = static_cast<uint32_t>(sm.mesh.vertices.size());
            const uint32_t first_i = static_cast<uint32_t>(sm.mesh.indices.size());
            auto push_v = [&](glm::vec3 p, glm::vec2 uv) {
                Vertex v{};
                v.position = p;
                v.normal = fwd;
                v.tangent = glm::vec4(right, 1.0f);
                v.uv0 = uv;
                v.uv1 = uv;
                v.uv2 = uv;
                v.color = glm::vec4(1.0f);
                sm.mesh.vertices.push_back(v);
            };
            push_v(ctr - right * hw - up * hh, glm::vec2(0.0f, 1.0f));
            push_v(ctr + right * hw - up * hh, glm::vec2(1.0f, 1.0f));
            push_v(ctr + right * hw + up * hh, glm::vec2(1.0f, 0.0f));
            push_v(ctr - right * hw + up * hh, glm::vec2(0.0f, 0.0f));
            sm.mesh.indices.push_back(base_v + 0u);
            sm.mesh.indices.push_back(base_v + 1u);
            sm.mesh.indices.push_back(base_v + 2u);
            sm.mesh.indices.push_back(base_v + 0u);
            sm.mesh.indices.push_back(base_v + 2u);
            sm.mesh.indices.push_back(base_v + 3u);
            SubMesh sub{};
            sub.first_index = first_i;
            sub.index_count = 6u;
            sub.material = mat_idx;
            sm.mesh.submeshes.push_back(sub);
            FmdlMeshInfo info{};
            info.material = mat_idx;
            info.vertex_count = 4u;
            info.index_count = 6u;
            info.render_flags = 0x120u;
            sm.meshes.push_back(info);
        }
        FinalizeBounds(sm);
        const ModelEntry* entry = models_.Get(sm.mesh.name, &sm);
        if (!entry || !entry->mesh) return;
        ApplyGlowClipFlags(models_.Textures(), *entry->mesh, sm, reader);
        PropInstance p;
        p.name = pname;
        p.mesh = entry->mesh.get();
        p.pos = origin;
        p.visible = visible;
        p.tint = glm::vec4(1.0f, 1.0f, 1.0f, alpha);
        p.source_id = next_source_id_++;
        prop_by_name_[p.name] = props_.size();
        props_.push_back(std::move(p));
    };

    register_smoke_cards("end_fan_veil", reader.EndFanVeilMaterialIndex(), glm::vec3(0.0f, 2.22f, -21.45f), true, 0.50f, {
        { {-0.54f,  0.00f, -0.44f }, { 0.88f, 0.34f,   0.0f } },
        { { 0.54f,  0.00f, -0.40f }, { 0.88f, 0.34f,   0.0f } },
        { { 0.00f,  0.00f, -0.32f }, { 1.18f, 0.36f,   0.0f } },
        { {-0.30f, -0.02f, -0.08f }, { 1.05f, 0.44f,   1.0f } },
        { { 0.30f, -0.02f,  0.10f }, { 1.05f, 0.44f,  -1.0f } },
        { { 0.00f, -0.06f,  0.34f }, { 1.15f, 0.50f,   0.0f } },
    });
    register_smoke_cards("end_smoke_burst", reader.EndSmokeBurstMaterialIndex(), glm::vec3(0.0f, 1.38f, -20.55f), false, 0.0f, {
        { {-0.38f,  0.65f, -0.98f }, { 0.82f, 0.78f,   4.0f } },
        { { 0.38f,  0.65f, -0.88f }, { 0.82f, 0.78f,  -4.0f } },
        { { 0.00f,  0.58f, -0.58f }, { 0.96f, 0.88f,   6.0f } },
        { {-0.35f,  0.12f, -0.32f }, { 0.84f, 0.92f,   8.0f } },
        { { 0.35f,  0.05f, -0.06f }, { 0.84f, 0.92f,  -8.0f } },
        { { 0.00f, -0.18f,  0.26f }, { 0.96f, 0.94f,   6.0f } },
        { {-0.32f,  0.30f,  0.54f }, { 0.84f, 0.88f,  -6.0f } },
        { { 0.32f, -0.25f,  0.80f }, { 0.84f, 0.86f,   5.0f } },
    });
    register_smoke_cards("end_corner_fog", reader.EndCornerFogMaterialIndex(), glm::vec3(0.0f, 1.05f, -20.20f), false, 0.0f, {
        { {-0.36f,  0.40f, -1.52f }, { 0.86f, 0.98f,   3.0f } },
        { { 0.36f,  0.25f, -1.34f }, { 0.86f, 0.98f,  -3.0f } },
        { { 0.00f, -0.22f, -1.06f }, { 0.98f, 0.95f,   5.0f } },
        { {-0.38f,  0.15f, -0.78f }, { 0.86f, 0.98f,  -6.0f } },
        { { 0.38f, -0.15f, -0.48f }, { 0.86f, 0.96f,   6.0f } },
        { { 0.00f,  0.35f, -0.18f }, { 0.98f, 1.00f,  -5.0f } },
        { {-0.34f, -0.26f,  0.16f }, { 0.86f, 0.92f,   7.0f } },
        { { 0.34f, -0.20f,  0.52f }, { 0.86f, 0.92f,  -7.0f } },
        { { 0.00f, -0.30f,  0.90f }, { 0.98f, 0.88f,   4.0f } },
        { { 0.00f, -0.36f,  1.28f }, { 0.96f, 0.82f,  -4.0f } },
    });

    size_t total_col_tris = 0;
    for (const auto& [cname, tris] : col_groups) {
        const uint32_t owner_id = end_collision_.AddOwner(cname);
        col_owners_[cname] = owner_id;
        end_collision_.AddTriangles(tris, glm::mat4(1.0f), -1, owner_id);
        total_col_tris += tris.size();
        const uint32_t surf_mat = (cname.find("Stairwell") != std::string::npos) ? 0x5F263606u : 0u;
        for (const auto& gt : tris) {
            SurfaceTriangle st;
            st.a = gt.a;
            st.b = gt.b;
            st.c = gt.c;
            st.material = surf_mat;
            surfaces_.push_back(st);
        }
    }
    end_collision_.Build();

    ambient_center_ = glm::vec3(3.5f, 0.2f, -11.0f);
    ambient_size_ = glm::vec3(18.0f, 10.0f, 28.0f);
    lighting_row_ = 0;
    bloom_override_ = true;
    bloom_weight_ = 1.35f;
    bloom_extraction_ = 1.65f;
    bloom_size_ = 2.05f;

    uint64_t next_lid = 0xC0CE5000ull;
    auto add_light = [&](const char* name, glm::vec3 pos, glm::vec3 color, float lumen, float temp, float outer_range,
                         bool cast_shadow, bool enabled, float light_size = 0.14f) {
        LightInstance l;
        l.name = name;
        l.type = LightType::Point;
        l.pos = pos;
        l.dir = glm::vec3(0.0f, -1.0f, 0.0f);
        l.color = color;
        l.photometric = true;
        l.lumen = lumen;
        l.temperature = temp;
        l.inner_range = 0.18f;
        l.outer_range = outer_range;
        l.exponent = 1.0f;
        l.light_size = light_size;
        l.cast_shadow = cast_shadow;
        l.enabled = enabled;
        l.id = next_lid++;
        light_by_name_[l.name] = lights_.size();
        lights_.push_back(std::move(l));
    };
    auto add_spot = [&](const char* name, glm::vec3 pos, glm::vec3 dir, glm::vec3 color, float lumen, float temp,
                        float outer_range, float umbra_deg, float penumbra_deg, float exponent, bool cast_shadow, bool enabled, float light_size = 0.14f) {
        LightInstance l;
        l.name = name;
        l.type = LightType::Spot;
        l.pos = pos;
        l.dir = glm::normalize(dir);
        l.color = color;
        l.photometric = true;
        l.lumen = lumen;
        l.temperature = temp;
        l.inner_range = 0.15f;
        l.outer_range = outer_range;
        l.umbra_deg = umbra_deg;
        l.penumbra_deg = penumbra_deg;
        l.exponent = exponent;
        l.light_size = light_size;
        l.cast_shadow = cast_shadow;
        l.enabled = enabled;
        l.id = next_lid++;
        light_by_name_[l.name] = lights_.size();
        lights_.push_back(std::move(l));
    };

    add_light("L_end_south_fill",    { 0.00f, 1.38f,  -1.85f}, {0.76f, 0.90f, 0.88f}, 2400.0f, 5600.0f, 10.5f, false, true, 0.75f);
    add_light("L_end_lamp_S1",       { 0.00f, 2.34f,  -4.50f}, {0.80f, 0.95f, 0.90f}, 2600.0f, 5500.0f, 11.5f, false, true, 0.55f);
    add_light("L_end_lamp_S2",       { 0.00f, 2.34f,  -9.00f}, {0.82f, 0.96f, 0.91f}, 2700.0f, 5500.0f, 11.5f, false, true, 0.55f);
    add_light("L_end_lamp_M1",       { 0.00f, 2.34f, -13.50f}, {0.82f, 0.96f, 0.91f}, 2800.0f, 5500.0f, 12.0f, false, true, 0.55f);
    add_spot ("L_end_lamp_N1",       { 0.00f, 2.34f, -17.50f}, { 0.00f, -0.96f, -0.28f}, {0.78f, 0.88f, 0.96f}, 1750.0f, 6100.0f, 11.5f, 162.0f, 96.0f, 1.45f, true,  true, 0.65f);
    add_spot ("L_end_fan_backlight", { 0.00f, 2.08f, -21.55f}, { 0.20f, -0.30f,  0.93f}, {0.42f, 0.80f, 1.00f}, 14800.0f, 7600.0f, 20.0f, 164.0f, 96.0f, 1.45f, true,  true, 0.65f);
    add_spot ("L_end_blood_key",     {-0.25f, 1.95f, -18.60f}, { 0.72f, -0.42f, -0.55f}, {0.46f, 0.82f, 1.00f}, 3600.0f, 7200.0f, 11.5f, 166.0f, 98.0f, 1.45f, true,  true, 0.65f);
    add_light("L_end_stair_bulb",    { 1.62f, 2.08f, -20.70f}, {0.96f, 0.95f, 0.92f}, 2600.0f, 5300.0f,  6.0f, true,  false, 0.32f);
    add_light("L_end_stair_glow",    { 2.60f, 0.15f, -20.70f}, {0.96f, 0.95f, 0.92f}, 1100.0f, 5300.0f,  1.55f, false, false, 0.75f);
    add_light("L_end_stair_mid",     { 3.80f,-0.75f, -20.70f}, {0.96f, 0.95f, 0.92f}, 2100.0f, 5300.0f,  2.75f, false, false, 0.85f);
    add_light("L_end_stair_deep",    { 5.20f,-1.55f, -20.70f}, {0.96f, 0.95f, 0.92f}, 2400.0f, 5300.0f,  3.80f, false, false, 0.90f);

    add_spot("L_end_chaser",       {0.40f, 2.50f, 0.0f}, {-0.18f, -0.68f, 0.68f}, {0.74f, 0.84f, 0.98f},
             620.0f, 6100.0f, 4.3f, 84.0f, 46.0f, 1.0f, false, false, 0.55f);
    add_light("L_end_door_throw", {0.0f, 1.64f, -19.35f}, {0.75f, 0.84f, 0.96f}, 525.0f, 6300.0f, 3.1f, false, false, 0.62f);
    add_light("L_basement_exit",  {6.08f, -1.12f, -20.48f}, {1.00f, 0.78f, 0.58f}, 260.0f, 4600.0f, 2.2f, false, false, 0.38f);
    add_spot ("L_end_strip",       {-0.62f, 2.30f, -20.95f}, {0.94f, -0.34f, 0.06f}, {0.34f, 0.60f, 1.0f}, 900.0f, 6500.0f, 4.6f, 74.0f, 18.0f, 1.0f, true, false, 0.25f);
    add_spot ("L_end_stair_wash",  { 1.72f, 1.80f, -20.70f}, {0.80f, -0.60f, 0.0f}, {1.0f, 0.83f, 0.67f}, 1500.0f, 5300.0f, 6.0f, 130.0f, 30.0f, 1.0f, false, false, 0.40f);
    add_spot ("L_end_mouth_spill", {-1.75f, 2.55f, 1.15f}, {0.22f, -0.96f, 0.06f}, {1.0f, 0.93f, 0.80f}, 5200.0f, 5000.0f, 7.0f, 172.0f, 90.0f, 1.0f, true, false, 0.30f);
    add_spot ("L_end_mouth_floor", {-0.62f, 2.62f, 0.95f}, {0.16f, -0.78f, -0.60f}, {1.0f, 0.90f, 0.74f}, 900.0f, 4800.0f, 6.5f, 118.0f, 30.0f, 1.0f, true, false, 0.30f);
    add_light("L_end_mouth_green", { 0.80f, 0.17f, 0.30f}, {0.72f, 1.0f, 0.30f}, 16.0f, 5500.0f, 1.1f, false, false, 0.10f);
    add_light("L_end_mouth_pink",  { 0.34f, 0.20f, 0.12f}, {1.0f, 0.30f, 0.78f}, 46.0f, 5500.0f, 1.9f, false, false, 0.12f);
    add_light("L_end_mouth_blue",  {-0.10f, 0.20f, 1.05f}, {0.34f, 0.40f, 1.0f}, 40.0f, 5500.0f, 1.9f, false, false, 0.12f);

    for (const char* hname : {"hsh_crawl_loop", "hsh_bound", "hsh_brace", "hsh_grab", "hsh_far_crawl"}) {
        if (auto pit = preloaded_props_.find(hname); pit != preloaded_props_.end()) {
            PropInstance p = pit->second;
            p.visible = false;
            p.had_prev_anim = false;
            p.had_vertex_motion = false;
            p.anim_dirty = true;
            p.last_anim_frame = -1e9f;
            p.source_id = next_source_id_++;
            prop_by_name_[p.name] = props_.size();
            props_.push_back(std::move(p));
        }
    }

    end_section_.ready = !statics_.empty();
    end_section_.key = glb_rel_path;
    end_section_.statics = statics_;
    end_section_.props = props_;
    end_section_.prop_by_name = prop_by_name_;
    end_section_.lights = lights_;
    end_section_.light_by_name = light_by_name_;
    end_section_.surfaces = surfaces_;
    end_section_.col_owners = col_owners_;
    end_section_.lighting_row = lighting_row_;
    end_section_.ambient_center = ambient_center_;
    end_section_.ambient_size = ambient_size_;

    end_set_active_ = true;
    LogInfo("concept: loaded end set {} (static_submeshes={}, dynamic_props={}, col_owners={}, col_tris={})",
            glb_rel_path, static_model.mesh.submeshes.size(), props_.size(), col_owners_.size(), total_col_tris);
    return !statics_.empty();
}

bool ConceptLoop::ReloadMainScene() {
    if (!end_set_active_) return true;
    end_set_active_ = false;
    if (main_section_.ready) {
        statics_ = main_section_.statics;
        props_ = main_section_.props;
        prop_by_name_ = main_section_.prop_by_name;
        lights_ = main_section_.lights;
        light_by_name_ = main_section_.light_by_name;
        surfaces_ = main_section_.surfaces;
        col_owners_ = main_section_.col_owners;
        lighting_row_ = main_section_.lighting_row;
        ambient_center_ = main_section_.ambient_center;
        ambient_size_ = main_section_.ambient_size;
        for (auto& [cname, cid] : col_owners_) {
            collision_.SetOwnerActive(cid, true);
        }
        return !statics_.empty();
    }
    col_owners_.clear();
    return LoadSceneJson();
}

bool ConceptLoop::SetCollisionOwnerActive(std::string_view owner_name, bool active) {
    auto it = col_owners_.find(std::string(owner_name));
    if (it == col_owners_.end()) return false;
    (end_set_active_ ? end_collision_ : collision_).SetOwnerActive(it->second, active);
    return true;
}

void ConceptLoop::WarpPlayer(glm::vec3 pos, float yaw_deg, float pitch_deg) {
    Player& p = game_.GetPlayer();
    p.locks = PadLocks{};
    p.spawned = true;
    p.controller.Reset();
    p.Warp(pos, glm::radians(yaw_deg - 180.0f));
    p.pitch = p.target_pitch = glm::radians(pitch_deg);
    p.handy_light.enable = false;
}

std::optional<std::string> ConceptLoop::ReadConceptFile(const std::string& rel_path) const {
    const std::filesystem::path full = ResolveAssetPath(rel_path);
    return ReadTextFile(full);
}

bool ConceptLoop::ConsumeDebugKey(std::string_view name) {
    if (name == "chase_caught" && debug_chase_caught_pending_) {
        debug_chase_caught_pending_ = false;
        return true;
    }
    return false;
}

bool ConceptLoop::TriggerLisaJumpscare() {
    static constexpr std::string_view kHallwayPackage = "/Assets/sh/level/promotion/pt_2014/hallway/pt14_hallway.fpk";
    static constexpr std::string_view kCatchDemo = "gc_p07_030";
    static constexpr uint32_t kConceptDemoStageId = 0xC0CE0000u;

    if (game_.Demos().IsPlaying(kCatchDemo)) {
        lisa_jumpscare_active_ = true;
        return true;
    }
    if (!lisa_demo_indexed_) {
        lisa_demo_indexed_ = game_.Demos().IndexPackageDemo(kHallwayPackage, kCatchDemo, kConceptDemoStageId);
        if (!lisa_demo_indexed_) {
            LogWarn("concept: failed to index Lisa attack demo {} from {}", kCatchDemo, kHallwayPackage);
            return false;
        }
    }
    Player& p = game_.GetPlayer();
    glm::vec3 pos = p.Feet();
    if (end_set_active_ && pos.x < 1.0f) {
        pos.x = std::clamp(pos.x, -0.25f, 0.25f);
    }
    const float fox_yaw = p.BodyFoxYaw();
    const glm::quat rot = glm::angleAxis(fox_yaw, glm::vec3(0.0f, 1.0f, 0.0f));
    game_.Demos().SetDemoTransform(kCatchDemo, rot, pos);
    if (!game_.Demos().Play(kCatchDemo, true)) {
        LogWarn("concept: failed to start Lisa attack demo {}", kCatchDemo);
        return false;
    }
    lisa_jumpscare_active_ = true;
    LogInfo("END_EVENT:lisa_jumpscare_started demo={} pos=({:.2f},{:.2f},{:.2f}) yaw={:.1f}",
            kCatchDemo, pos.x, pos.y, pos.z, glm::degrees(fox_yaw));
    return true;
}

bool ConceptLoop::IsLisaJumpscarePlaying() const {
    return lisa_jumpscare_active_ || game_.Demos().IsPlaying("gc_p07_030");
}

void ConceptLoop::ParseFig1cTablesFromDisk() {
    if (fig1c_tables_loaded_) return;
    fig1c_head_poses_.clear();
    fig1c_ball_poses_.clear();
    fig1c_key_energies_.clear();
    shot1c_door_angles_.clear();

    if (const auto text = ReadTextFile(ResolveAssetPath("fig1c_world_poses.json"))) {
        json::Value doc;
        std::string err;
        if (json::Parse(*text, doc, &err) && doc.IsObject()) {
            const json::Value* frames_obj = doc.Find("frames");
            const json::Value* root = (frames_obj && frames_obj->IsObject()) ? frames_obj : &doc;
            for (const auto& [k, v] : root->object) {
                if (!v.IsObject()) continue;
                int fi = 0;
                try {
                    fi = std::stoi(k);
                } catch (...) {
                    continue;
                }
                if (const json::Value* hb = v.Find("child_head_bone"); hb && hb->IsArray()) {
                    std::array<float, 16> m{};
                    bool ok_m = false;
                    if (hb->Size() == 4 && hb->At(0)->IsArray() && hb->At(0)->Size() >= 4) {
                        for (size_t r = 0; r < 4; ++r) {
                            const json::Value* row = hb->At(r);
                            for (size_t c = 0; c < 4; ++c) m[r * 4 + c] = static_cast<float>(row->At(c)->number);
                        }
                        ok_m = true;
                    } else if (hb->Size() >= 16) {
                        for (size_t i = 0; i < 16; ++i) m[i] = static_cast<float>(hb->At(i)->number);
                        ok_m = true;
                    }
                    if (ok_m) fig1c_head_poses_[fi] = m;
                }
                if (const json::Value* tb = v.Find("toy_ball"); tb && tb->IsObject() && tb->Bool("active", false)) {
                    if (const json::Value* w = tb->Find("world"); w && w->IsArray()) {
                        if (w->Size() == 4 && w->At(0)->IsArray() && w->At(0)->Size() >= 4) {
                            fig1c_ball_poses_[fi] = glm::vec3(static_cast<float>(w->At(0)->At(3)->number),
                                                              static_cast<float>(w->At(1)->At(3)->number),
                                                              static_cast<float>(w->At(2)->At(3)->number));
                        } else if (w->Size() >= 16) {
                            fig1c_ball_poses_[fi] = glm::vec3(static_cast<float>(w->At(3)->number),
                                                              static_cast<float>(w->At(7)->number),
                                                              static_cast<float>(w->At(11)->number));
                        }
                    }
                }
                if (const json::Value* ke = v.Find("key_light_energy_W")) {
                    fig1c_key_energies_[fi] = static_cast<float>(ke->number);
                }
            }
        }
    }
    if (const auto text = ReadTextFile(ResolveAssetPath("shot1c_door.json"))) {
        json::Value doc;
        std::string err;
        if (json::Parse(*text, doc, &err) && doc.IsObject()) {
            if (const json::Value* frames = doc.Find("frames"); frames && frames->IsObject()) {
                for (const auto& [k, v] : frames->object) {
                    if (!v.IsObject()) continue;
                    int fi = 0;
                    try {
                        fi = std::stoi(k);
                    } catch (...) {
                        continue;
                    }
                    if (const json::Value* ang = v.Find("door_open_deg")) {
                        shot1c_door_angles_[fi] = static_cast<float>(ang->number);
                    }
                }
            }
        }
    }
    fig1c_tables_loaded_ = true;
    LogInfo("concept: pre-parsed fig1c tables (poses={}, balls={}, energies={}, door_angles={})",
            fig1c_head_poses_.size(), fig1c_ball_poses_.size(), fig1c_key_energies_.size(), shot1c_door_angles_.size());
}

bool ConceptLoop::SampleFig1cPose(int frame, std::array<float, 16>& out) const {
    auto it = fig1c_head_poses_.find(frame);
    if (it == fig1c_head_poses_.end()) it = fig1c_head_poses_.find(861);
    if (it == fig1c_head_poses_.end()) return false;
    out = it->second;
    return true;
}

bool ConceptLoop::SampleFig1cBall(int frame, glm::vec3& out) const {
    auto it = fig1c_ball_poses_.find(frame);
    if (it == fig1c_ball_poses_.end()) it = fig1c_ball_poses_.find(777);
    if (it == fig1c_ball_poses_.end()) return false;
    out = it->second;
    return true;
}

bool ConceptLoop::SampleFig1cKeyEnergy(int frame, float& out) const {
    auto it = fig1c_key_energies_.find(frame);
    if (it == fig1c_key_energies_.end()) return false;
    out = it->second;
    return true;
}

bool ConceptLoop::SampleShot1cDoorAngle(int frame, float& out) const {
    auto it = shot1c_door_angles_.find(frame);
    if (it == shot1c_door_angles_.end()) return false;
    out = it->second;
    return true;
}

struct ConceptLoop::PreloadState {
    struct ParsedAnimProp {
        std::string name;
        std::string manifest_rel;
        std::string asset_key;
        std::shared_ptr<FmdlModel> parsed;
        std::vector<std::string> sub_mat_names;
        json::Value manifest_doc;
        bool has_materials_cfg = false;
        std::shared_ptr<VertexAnimCache> vac;
        float fps = 29.97f;
        float start_frame = 0.0f;
        bool rt_exclude = false;
        bool ok = false;
    };
    struct ParsedStaticGlb {
        std::string asset_key;
        FmdlModel parsed;
    };

    std::thread worker;
    std::atomic<bool> worker_done{false};
    bool worker_joined = false;
    bool end_set_only = false;
    bool open_tex_done = false;
    bool set_1e_tex_done = false;
    bool swarm_decals_tex_done = false;
    bool toy_tex_done = false;
    bool end_tex_done = false;
    std::string open_key_prefix;
    std::string set_1e_key_prefix;
    std::string swarm_decals_key_prefix;
    std::string toy_key_prefix;
    std::string end_key_prefix;

    bool has_hsh_native_mat = false;
    FmdlMaterial hsh_native_mat;
    std::unordered_set<std::string> already_uploaded_tex;

    using Image = TextureManager::DecodedModImage;
    static constexpr size_t kImageWindow = 24;
    std::array<std::optional<Image>, kImageWindow> decoded;
    std::mutex image_mutex;
    std::condition_variable image_space;
    size_t tex_cursor = 0;
    size_t texture_count = 0;
    bool cancelled = false;

    void DecodeTextures(const std::vector<std::string>& paths, unsigned max_threads) {
        const unsigned hw = std::clamp(std::thread::hardware_concurrency(), 1u, max_threads);
        const size_t count = std::min<size_t>(hw, paths.size());
        std::atomic<size_t> next{0};
        std::vector<std::thread> pool;
        pool.reserve(count);
        for (size_t t = 0; t < count; ++t) {
            pool.emplace_back([&]() {
                for (;;) {
                    const size_t i = next.fetch_add(1, std::memory_order_relaxed);
                    if (i >= paths.size()) return;
                    {
                        std::unique_lock lock(image_mutex);
                        image_space.wait(lock, [&] { return cancelled || i < tex_cursor + kImageWindow; });
                        if (cancelled) return;
                    }
                    Image image;
                    const bool ok = TextureManager::DecodeModImageAsync(paths[i], image);
                    std::lock_guard lock(image_mutex);
                    if (cancelled) return;
                    if (ok) ++texture_count;
                    decoded[i % kImageWindow].emplace(ok ? std::move(image) : Image{});
                }
            });
        }
        for (auto& thread : pool) thread.join();
    }

    bool TakeImage(Image& image) {
        {
            std::lock_guard lock(image_mutex);
            auto& slot = decoded[tex_cursor % kImageWindow];
            if (!slot) return false;
            image = std::move(*slot);
            slot.reset();
            ++tex_cursor;
        }
        image_space.notify_all();
        return true;
    }

    void CancelDecode() {
        {
            std::lock_guard lock(image_mutex);
            cancelled = true;
        }
        image_space.notify_all();
    }

    std::vector<ParsedStaticGlb> static_glbs;
    size_t static_cursor = 0;

    std::vector<ParsedAnimProp> anim_props;
    size_t anim_cursor = 0;

    std::unordered_map<std::string, CachedPcm> decoded_audio;
    std::unordered_map<int, std::array<float, 16>> fig1c_head_poses;
    std::unordered_map<int, glm::vec3> fig1c_ball_poses;
    std::unordered_map<int, float> fig1c_key_energies;
    std::unordered_map<int, float> shot1c_door_angles;

    int stage = 0;
    uint64_t main_next_lid = 0xC0CE1000ull;
    std::chrono::steady_clock::time_point last_poll{};
    bool has_last_poll = false;
};

bool ConceptLoop::IsPreloadWorkerRunning() const {
    return preload_ && !preload_->worker_joined;
}

void ConceptLoop::CancelAsyncPreload() {
    if (!preload_) return;
    preload_->CancelDecode();
    if (preload_->worker.joinable()) {
        preload_->worker.join();
    }
    preload_.reset();
}

void ConceptLoop::BeginAsyncPreload() {
    if (main_section_.ready && end_section_.ready) return;
    if (preload_) return;

    LoadConceptNatives(vfs_);
    preload_ = std::make_unique<PreloadState>();
    PreloadState* st = preload_.get();

    const std::string hsh_fmdl = "/Assets/sh/chara/hsh/Scenes/hsh0_main0_def.fmdl";
    if (!vfs_.ReadFile(hsh_fmdl)) {
        vfs_.LoadPackage("/Assets/sh/pack/resident.fpk");
    }
    if (const auto fmdl_bytes = vfs_.ReadFile(hsh_fmdl)) {
        FmdlModel native_model;
        if (LoadFmdl(*fmdl_bytes, hsh_fmdl, native_model) && !native_model.materials.empty()) {
            st->hsh_native_mat = native_model.materials[0];
            st->has_hsh_native_mat = true;
        }
    }
    st->already_uploaded_tex = models_.Textures().Names();

    const std::filesystem::path open_path = ResolveAssetPath(kOpenSetGlbPath);
    const std::filesystem::path set_1e_path = ResolveAssetPath(kSet1EGlbPath);
    const std::filesystem::path swarm_decals_path = ResolveAssetPath(kSwarmDecalsGlbPath);
    const std::filesystem::path toy_path = ResolveAssetPath(kToySetGlbPath);
    const std::filesystem::path end_path = ResolveAssetPath(kEndSetGlbPath);
    const std::filesystem::path content_dir = content_dir_;
    const std::filesystem::path fig1c_poses_path = ResolveAssetPath("fig1c_world_poses.json");
    const std::filesystem::path door_angles_path = ResolveAssetPath("shot1c_door.json");

    struct StaticSpec {
        std::string rel;
        std::filesystem::path full;
    };
    std::vector<StaticSpec> static_specs;
    for (const char* rel : {
             "models/pt_door_frame_v002.glb", "models/pt_door1_frame_v001.glb", "models/pt_door2_frame_v005.glb", "models/pt_door_white_v002.glb", "models/pt_door1_white_v003.glb",
             "models/door2_v016.glb", "models/purple_ball_v002.glb", "models/green_ball.glb"}) {
        const auto fp = ResolveAssetPath(rel);
        std::error_code ec;
        if (std::filesystem::is_regular_file(fp, ec)) {
            static_specs.push_back({rel, fp});
        }
    }

    struct AnimSpec {
        std::string name;
        std::string manifest_rel;
        std::filesystem::path manifest_full;
    };
    std::vector<AnimSpec> anim_specs;
    for (const std::pair<const char*, const char*>& entry : std::vector<std::pair<const char*, const char*>>{
             {"fig1c_child", "props/fig1c_m01/fig1c_child/prop.json"},
             {"fig1c_adult", "props/fig1c_m01/fig1c_adult/prop.json"},
             {"fig1c_child_eyes", "props/fig1c_m01/fig1c_child_eyes/prop.json"},
             {"fig1c_child_hair", "props/fig1c_m01/fig1c_child_hair/prop.json"},
             {"fig1c_bigcenti", "props/fig1c_m01/fig1c_bigcenti/prop.json"},
             {"fig1c_floor_centipede", "props/centipede/prop_v11.json"},
             {"fig1c_centipede_01", "props/fig1c_m01/fig1c_centipede_01/prop.json"},
             {"fig1c_centipede_02", "props/fig1c_m01/fig1c_centipede_02/prop.json"},
             {"fig1c_centipede_03", "props/fig1c_m01/fig1c_centipede_03/prop.json"},
             {"fig1c_centipede_04", "props/fig1c_m01/fig1c_centipede_04/prop.json"},
             {"fig1c_centipede_05", "props/fig1c_m01/fig1c_centipede_05/prop.json"},
             {"fig1c_centipede_06", "props/fig1c_m01/fig1c_centipede_06/prop.json"},
             {"child_kneel", "props/child_kneel/prop.json"},
             {"slug", "props/slug/prop.json"},
             {"hsh_loom", "props/hsh/hsh_loom_v3.json"},
             {"hsh_dive", "props/hsh/hsh_dive_v3.json"},
             {"hsh_bound", "props/hsh/hsh_bound_v2.json"},
             {"hsh_brace", "props/hsh/hsh_brace_v2.json"},
             {"hsh_grab", "props/hsh/hsh_grab_v5.json"},
             {"hsh_far_crawl", "props/hsh/hsh_far_crawl_v6.json"}}) {
        const auto fp = ResolveAssetPath(entry.second);
        std::error_code ec;
        if (std::filesystem::is_regular_file(fp, ec)) {
            anim_specs.push_back({entry.first, entry.second, fp});
        }
    }

    st->open_key_prefix = std::format("/Assets/concept/open_set_{:016x}", Fnv1a64(kOpenSetGlbPath));
    st->set_1e_key_prefix = std::format("/Assets/concept/set_1e_{:016x}", Fnv1a64(kSet1EGlbPath));
    st->swarm_decals_key_prefix = std::format("/Assets/concept/swarm_decals_{:016x}", Fnv1a64(kSwarmDecalsGlbPath));
    st->toy_key_prefix = std::format("/Assets/concept/toy_set_{:016x}", Fnv1a64(kToySetGlbPath));
    st->end_key_prefix = std::format("/Assets/concept/end_set_{:016x}", Fnv1a64(kEndSetGlbPath));

    st->worker = std::thread([st, open_path, set_1e_path, swarm_decals_path, toy_path, end_path, content_dir, fig1c_poses_path, door_angles_path,
                              static_specs = std::move(static_specs), anim_specs = std::move(anim_specs)]() {
        const auto t0 = std::chrono::steady_clock::now();
        std::unordered_set<std::string> tex_set;
        auto collect_mats = [&](const std::vector<FmdlMaterial>& mats) {
            for (const FmdlMaterial& m : mats) {
                for (const auto& [slot, path] : m.textures) {
                    if (!path.empty()) tex_set.insert(path);
                }
            }
        };

        if (const auto bytes = ReadModelFile(open_path)) {
            EndSetGlbReader reader;
            if (reader.Parse(*bytes, st->open_key_prefix, true, SetGlbKind::OpenSet)) {
                st->open_tex_done = true;
                collect_mats(reader.Materials());
            }
        }
        if (const auto bytes = ReadModelFile(set_1e_path)) {
            EndSetGlbReader reader;
            if (reader.Parse(*bytes, st->set_1e_key_prefix, true, SetGlbKind::Set1E)) {
                st->set_1e_tex_done = true;
                collect_mats(reader.Materials());
            }
        }
        if (const auto bytes = ReadModelFile(swarm_decals_path)) {
            EndSetGlbReader reader;
            if (reader.Parse(*bytes, st->swarm_decals_key_prefix, true, SetGlbKind::Set1E)) {
                st->swarm_decals_tex_done = true;
                collect_mats(reader.Materials());
            }
        }
        if (const auto bytes = ReadModelFile(toy_path)) {
            EndSetGlbReader reader;
            if (reader.Parse(*bytes, st->toy_key_prefix, true, SetGlbKind::ToySet)) {
                st->toy_tex_done = true;
                collect_mats(reader.Materials());
            }
        }
        if (const auto bytes = ReadModelFile(end_path)) {
            EndSetGlbReader reader;
            if (reader.Parse(*bytes, st->end_key_prefix, true, SetGlbKind::EndSet)) {
                st->end_tex_done = true;
                collect_mats(reader.Materials());
            }
        }

        for (const auto& sp : static_specs) {
            const auto bytes = ReadModelFile(sp.full);
            if (!bytes) continue;
            PreloadState::ParsedStaticGlb out;
            out.asset_key = "/Assets/concept/" + sp.rel;
            std::string err;
            if (LoadGltfModel(*bytes, out.asset_key, nullptr, out.parsed, &err)) {
                collect_mats(out.parsed.materials);
                st->static_glbs.push_back(std::move(out));
            }
        }

        std::unordered_map<std::string, size_t> manifest_cache_idx;
        for (const auto& ap : anim_specs) {
            if (auto cit = manifest_cache_idx.find(ap.manifest_rel); cit != manifest_cache_idx.end()) {
                auto dup = st->anim_props[cit->second];
                dup.name = ap.name;
                st->anim_props.push_back(std::move(dup));
                continue;
            }
            const auto text = ReadTextFile(ap.manifest_full);
            if (!text) continue;
            PreloadState::ParsedAnimProp item;
            item.name = ap.name;
            item.manifest_rel = ap.manifest_rel;
            std::string err;
            if (!json::Parse(*text, item.manifest_doc, &err) || !item.manifest_doc.IsObject()) continue;
            const json::Value* materials_json = item.manifest_doc.Find("materials");
            item.has_materials_cfg = materials_json && materials_json->IsObject() && !materials_json->object.empty();
            const std::string native_fmdl = item.manifest_doc.String("native_fmdl");
            const std::string cache_scope = item.has_materials_cfg
                ? ap.manifest_rel
                : (!native_fmdl.empty() ? ("native:" + native_fmdl) : std::string{});
            const std::string model_rel = JoinRelPath(ap.manifest_rel, item.manifest_doc.String("model"));
            const std::string vac_rel = JoinRelPath(ap.manifest_rel, item.manifest_doc.String("vertex_cache"));
            if (model_rel.empty() || vac_rel.empty()) continue;

            const std::filesystem::path model_full = ap.manifest_full.parent_path() / pt::os::PathFromUtf8(item.manifest_doc.String("model"));
            const std::filesystem::path vac_full = ap.manifest_full.parent_path() / pt::os::PathFromUtf8(item.manifest_doc.String("vertex_cache"));
            const auto glb_bytes = ReadModelFile(model_full);
            if (!glb_bytes) continue;
            item.asset_key = cache_scope.empty() ? ("/Assets/concept/" + model_rel)
                                                 : ("/Assets/concept/" + cache_scope + "::" + model_rel);
            item.parsed = std::make_shared<FmdlModel>();
            if (!LoadGltfModel(*glb_bytes, item.asset_key, nullptr, *item.parsed, &err)) continue;
            if (!native_fmdl.empty() && st->has_hsh_native_mat) {
                for (FmdlMaterial& pm : item.parsed->materials) {
                    const std::string orig_name = pm.name;
                    if (item.parsed->materials.size() > 1 && orig_name != "hsh_skin_white_male" &&
                        orig_name.find("hsh_skin") == std::string::npos) {
                        continue;
                    }
                    pm = st->hsh_native_mat;
                    pm.name = orig_name;
                }
            }
            item.sub_mat_names = CollectSubmeshMaterialNames(*item.parsed);
            ApplyConceptMaterialPreUpload(*item.parsed, item.has_materials_cfg ? materials_json : nullptr, item.sub_mat_names);
            collect_mats(item.parsed->materials);

            auto vac = std::make_shared<VertexAnimCache>();
            if (LoadVertexAnimCache(vac_full, *vac, &err) && vac->vertex_count == item.parsed->mesh.vertices.size()) {
                item.vac = std::move(vac);
                item.fps = static_cast<float>(item.manifest_doc.Number("fps", item.vac->fps));
                item.start_frame = static_cast<float>(item.manifest_doc.Number("start_frame", item.vac->start_frame));
                item.rt_exclude = item.manifest_doc.Bool("rt_exclude", false);
                item.ok = true;
                manifest_cache_idx[ap.manifest_rel] = st->anim_props.size();
                st->anim_props.push_back(std::move(item));
            }
        }

        std::vector<std::string> tex_list;
        tex_list.reserve(tex_set.size());
        for (const std::string& t : tex_set) {
            if (!st->already_uploaded_tex.contains(t)) tex_list.push_back(t);
        }
        st->DecodeTextures(tex_list, 8);

        std::error_code ec;
        const std::filesystem::path audio_dir = content_dir / "audio";
        if (std::filesystem::is_directory(audio_dir, ec)) {
            for (const auto& de : std::filesystem::directory_iterator(audio_dir, ec)) {
                if (!de.is_regular_file(ec) || de.path().extension() != ".ogg") continue;
                const auto ogg = ReadBinaryFile(de.path());
                if (!ogg) continue;
                LisaDatePcm pcm;
                if (LisaDateDecodeOgg(*ogg, pcm)) {
                    CachedPcm c;
                    c.rate = pcm.rate;
                    c.channels = pcm.channels;
                    c.samples = std::move(pcm.samples);
                    st->decoded_audio.emplace(de.path().stem().string(), std::move(c));
                }
            }
        }

        if (const auto text = ReadTextFile(fig1c_poses_path)) {
            json::Value doc;
            std::string err;
            if (json::Parse(*text, doc, &err) && doc.IsObject()) {
                const json::Value* frames_obj = doc.Find("frames");
                const json::Value* root = (frames_obj && frames_obj->IsObject()) ? frames_obj : &doc;
                for (const auto& [k, v] : root->object) {
                    if (!v.IsObject()) continue;
                    int fi = 0;
                    try { fi = std::stoi(k); } catch (...) { continue; }
                    if (const json::Value* hb = v.Find("child_head_bone"); hb && hb->IsArray()) {
                        std::array<float, 16> m{};
                        bool ok_m = false;
                        if (hb->Size() == 4 && hb->At(0)->IsArray() && hb->At(0)->Size() >= 4) {
                            for (size_t r = 0; r < 4; ++r) {
                                const json::Value* row = hb->At(r);
                                for (size_t c = 0; c < 4; ++c) m[r * 4 + c] = static_cast<float>(row->At(c)->number);
                            }
                            ok_m = true;
                        } else if (hb->Size() >= 16) {
                            for (size_t i = 0; i < 16; ++i) m[i] = static_cast<float>(hb->At(i)->number);
                            ok_m = true;
                        }
                        if (ok_m) st->fig1c_head_poses[fi] = m;
                    }
                    if (const json::Value* tb = v.Find("toy_ball"); tb && tb->IsObject() && tb->Bool("active", false)) {
                        if (const json::Value* w = tb->Find("world"); w && w->IsArray()) {
                            if (w->Size() == 4 && w->At(0)->IsArray() && w->At(0)->Size() >= 4) {
                                st->fig1c_ball_poses[fi] = glm::vec3(static_cast<float>(w->At(0)->At(3)->number),
                                                                     static_cast<float>(w->At(1)->At(3)->number),
                                                                     static_cast<float>(w->At(2)->At(3)->number));
                            } else if (w->Size() >= 16) {
                                st->fig1c_ball_poses[fi] = glm::vec3(static_cast<float>(w->At(3)->number),
                                                                     static_cast<float>(w->At(7)->number),
                                                                     static_cast<float>(w->At(11)->number));
                            }
                        }
                    }
                    if (const json::Value* ke = v.Find("key_light_energy_W")) {
                        st->fig1c_key_energies[fi] = static_cast<float>(ke->number);
                    }
                }
            }
        }
        if (const auto text = ReadTextFile(door_angles_path)) {
            json::Value doc;
            std::string err;
            if (json::Parse(*text, doc, &err) && doc.IsObject()) {
                if (const json::Value* frames = doc.Find("frames"); frames && frames->IsObject()) {
                    for (const auto& [k, v] : frames->object) {
                        if (!v.IsObject()) continue;
                        int fi = 0;
                        try { fi = std::stoi(k); } catch (...) { continue; }
                        if (const json::Value* ang = v.Find("door_open_deg")) {
                            st->shot1c_door_angles[fi] = static_cast<float>(ang->number);
                        }
                    }
                }
            }
        }

        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        LogInfo("concept: async preload worker finished in {:.1f} ms ({} textures, {} static glbs, {} anim props, {} audio clips)",
                ms, st->texture_count, st->static_glbs.size(), st->anim_props.size(), st->decoded_audio.size());
        st->worker_done.store(true, std::memory_order_release);
    });
}

void ConceptLoop::BeginEndSetAsyncPreload() {
    if (end_section_.ready || preload_) return;

    LoadConceptNatives(vfs_);
    preload_ = std::make_unique<PreloadState>();
    PreloadState* st = preload_.get();
    st->end_set_only = true;

    const std::string hsh_fmdl = "/Assets/sh/chara/hsh/Scenes/hsh0_main0_def.fmdl";
    if (!vfs_.ReadFile(hsh_fmdl)) {
        vfs_.LoadPackage("/Assets/sh/pack/resident.fpk");
    }
    if (const auto fmdl_bytes = vfs_.ReadFile(hsh_fmdl)) {
        FmdlModel native_model;
        if (LoadFmdl(*fmdl_bytes, hsh_fmdl, native_model) && !native_model.materials.empty()) {
            st->hsh_native_mat = native_model.materials[0];
            st->has_hsh_native_mat = true;
        }
    }
    st->already_uploaded_tex = models_.Textures().Names();
    const std::filesystem::path end_path = ResolveAssetPath(kEndSetGlbPath);
    st->end_key_prefix = std::format("/Assets/concept/end_set_{:016x}", Fnv1a64(kEndSetGlbPath));

    struct AnimSpec {
        std::string name;
        std::string manifest_rel;
        std::filesystem::path manifest_full;
    };
    std::vector<AnimSpec> anim_specs;
    for (const std::pair<const char*, const char*>& entry : std::vector<std::pair<const char*, const char*>>{
             {"hsh_bound", "props/hsh/hsh_bound_v2.json"},
             {"hsh_brace", "props/hsh/hsh_brace_v2.json"},
             {"hsh_grab", "props/hsh/hsh_grab_v5.json"},
             {"hsh_far_crawl", "props/hsh/hsh_far_crawl_v6.json"}}) {
        if (preloaded_props_.contains(entry.first)) continue;
        const auto fp = ResolveAssetPath(entry.second);
        std::error_code ec;
        if (std::filesystem::is_regular_file(fp, ec)) {
            anim_specs.push_back({entry.first, entry.second, fp});
        }
    }

    st->worker = std::thread([st, end_path, anim_specs = std::move(anim_specs)]() {
        const auto t0 = std::chrono::steady_clock::now();
        std::unordered_set<std::string> tex_set;
        auto collect_mats = [&](const std::vector<FmdlMaterial>& mats) {
            for (const FmdlMaterial& m : mats) {
                for (const auto& [slot, path] : m.textures) {
                    if (!path.empty()) tex_set.insert(path);
                }
            }
        };

        if (const auto bytes = ReadModelFile(end_path)) {
            EndSetGlbReader reader;
            if (reader.Parse(*bytes, st->end_key_prefix, true, SetGlbKind::EndSet)) {
                st->end_tex_done = true;
                collect_mats(reader.Materials());
            }
        }

        for (const auto& ap : anim_specs) {
            const auto text = ReadTextFile(ap.manifest_full);
            if (!text) continue;
            PreloadState::ParsedAnimProp item;
            item.name = ap.name;
            item.manifest_rel = ap.manifest_rel;
            std::string err;
            if (!json::Parse(*text, item.manifest_doc, &err) || !item.manifest_doc.IsObject()) continue;
            const json::Value* materials_json = item.manifest_doc.Find("materials");
            item.has_materials_cfg = materials_json && materials_json->IsObject() && !materials_json->object.empty();
            const std::string native_fmdl = item.manifest_doc.String("native_fmdl");
            const std::string cache_scope = item.has_materials_cfg
                ? ap.manifest_rel
                : (!native_fmdl.empty() ? ("native:" + native_fmdl) : std::string{});
            const std::string model_rel = JoinRelPath(ap.manifest_rel, item.manifest_doc.String("model"));
            const std::string vac_rel = JoinRelPath(ap.manifest_rel, item.manifest_doc.String("vertex_cache"));
            if (model_rel.empty() || vac_rel.empty()) continue;
            const std::filesystem::path model_full = ap.manifest_full.parent_path() / pt::os::PathFromUtf8(item.manifest_doc.String("model"));
            const std::filesystem::path vac_full = ap.manifest_full.parent_path() / pt::os::PathFromUtf8(item.manifest_doc.String("vertex_cache"));
            const auto glb_bytes = ReadModelFile(model_full);
            if (!glb_bytes) continue;
            item.asset_key = cache_scope.empty() ? ("/Assets/concept/" + model_rel)
                                                 : ("/Assets/concept/" + cache_scope + "::" + model_rel);
            item.parsed = std::make_shared<FmdlModel>();
            if (!LoadGltfModel(*glb_bytes, item.asset_key, nullptr, *item.parsed, &err)) continue;
            if (!native_fmdl.empty() && st->has_hsh_native_mat) {
                for (FmdlMaterial& pm : item.parsed->materials) {
                    const std::string orig_name = pm.name;
                    if (item.parsed->materials.size() > 1 && orig_name != "hsh_skin_white_male" &&
                        orig_name.find("hsh_skin") == std::string::npos) {
                        continue;
                    }
                    pm = st->hsh_native_mat;
                    pm.name = orig_name;
                }
            }
            item.sub_mat_names = CollectSubmeshMaterialNames(*item.parsed);
            ApplyConceptMaterialPreUpload(*item.parsed, item.has_materials_cfg ? materials_json : nullptr, item.sub_mat_names);
            collect_mats(item.parsed->materials);
            auto vac = std::make_shared<VertexAnimCache>();
            if (LoadVertexAnimCache(vac_full, *vac, &err) && vac->vertex_count == item.parsed->mesh.vertices.size()) {
                item.vac = std::move(vac);
                item.fps = static_cast<float>(item.manifest_doc.Number("fps", item.vac->fps));
                item.start_frame = static_cast<float>(item.manifest_doc.Number("start_frame", item.vac->start_frame));
                item.rt_exclude = item.manifest_doc.Bool("rt_exclude", false);
                item.ok = true;
                st->anim_props.push_back(std::move(item));
            }
        }

        std::vector<std::string> tex_list;
        tex_list.reserve(tex_set.size());
        for (const std::string& t : tex_set) {
            if (!st->already_uploaded_tex.contains(t)) tex_list.push_back(t);
        }
        st->DecodeTextures(tex_list, 4);

        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        LogInfo("concept: async end-set preload worker finished in {:.1f} ms ({} textures, {} anim props)",
                ms, st->texture_count, st->anim_props.size());
        st->worker_done.store(true, std::memory_order_release);
    });
}

bool ConceptLoop::StepAsyncPreload(double budget_ms) {
    if (preload_ && preload_->end_set_only) {
        if (end_section_.ready) {
            CancelAsyncPreload();
            return true;
        }
    } else if (main_section_.ready && end_section_.ready) {
        CancelAsyncPreload();
        return true;
    }
    if (!preload_) {
        BeginAsyncPreload();
    }
    PreloadState* st = preload_.get();
    const auto t_start = std::chrono::steady_clock::now();
    auto over_budget = [&]() {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t_start).count() >= budget_ms;
    };

    const bool done = st->worker_done.load(std::memory_order_acquire);
    if (!st->worker_joined) {
        for (;;) {
            PreloadState::Image image;
            if (!st->TakeImage(image)) break;
            if (!image.levels.empty()) models_.Textures().UploadDecodedModImage(image);
            if (over_budget()) return false;
        }
    }
    if (!done) {
        if (!st->end_set_only) {
            const auto now = std::chrono::steady_clock::now();
            if (st->has_last_poll) {
                const double dt_ms = std::chrono::duration<double, std::milli>(now - st->last_poll).count();
                if (dt_ms < 0.5) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(15));
                }
            }
            st->last_poll = std::chrono::steady_clock::now();
            st->has_last_poll = true;
        }
        return false;
    }
    if (!st->worker_joined) {
        if (st->worker.joinable()) st->worker.join();
        st->worker_joined = true;
        if (st->open_tex_done) open_set_converted_key_ = st->open_key_prefix;
        if (st->set_1e_tex_done) set_1e_converted_key_ = st->set_1e_key_prefix;
        if (st->swarm_decals_tex_done) swarm_decals_converted_key_ = st->swarm_decals_key_prefix;
        if (st->toy_tex_done) toy_set_converted_key_ = st->toy_key_prefix;
        if (st->end_tex_done) end_set_converted_key_ = st->end_key_prefix;
        for (auto& [k, v] : st->decoded_audio) {
            pcm_cache_[k] = std::move(v);
        }
        st->decoded_audio.clear();
        if (!st->fig1c_head_poses.empty() || !st->shot1c_door_angles.empty()) {
            fig1c_head_poses_ = std::move(st->fig1c_head_poses);
            fig1c_ball_poses_ = std::move(st->fig1c_ball_poses);
            fig1c_key_energies_ = std::move(st->fig1c_key_energies);
            shot1c_door_angles_ = std::move(st->shot1c_door_angles);
            fig1c_tables_loaded_ = true;
        }
        st->stage = 2;
        if (over_budget()) return false;
    }

    if (st->stage == 2) {
        if (title_atlas_tex_ == 0) {
            const auto atlas_path = ResolveAssetPath("textures/title_silent_hills_glyphs.png");
            if (std::filesystem::exists(atlas_path)) {
                title_atlas_tex_ = models_.Textures().LoadImageFile(atlas_path, "concept:title_silent_hills_glyphs");
            }
        }
        while (st->static_cursor < st->static_glbs.size()) {
            auto& g = st->static_glbs[st->static_cursor++];
            models_.Get(g.asset_key, &g.parsed);
            g.parsed = FmdlModel{};
            if (over_budget()) return false;
        }
        st->static_glbs.clear();
        st->static_glbs.shrink_to_fit();
        st->stage = 3;
        if (over_budget()) return false;
    }

    if (st->stage == 3) {
        while (st->anim_cursor < st->anim_props.size()) {
            auto& item = st->anim_props[st->anim_cursor++];
            if (!item.ok || !item.vac) continue;
            const ModelEntry* entry = models_.Get(item.asset_key, item.parsed.get());
            if (!entry || !entry->mesh) continue;
            const json::Value* mats_cfg = item.has_materials_cfg ? item.manifest_doc.Find("materials") : nullptr;
            ApplyConceptMaterialPostUpload(models_.Textures(), *entry->mesh, item.sub_mat_names, mats_cfg);
            MeshData dyn = item.parsed->mesh;
            dyn.submeshes = entry->mesh->submeshes;
            const bool is_dup = (item.name.find("_dup") != std::string::npos);
            if (is_dup) {
                for (auto& sm : dyn.submeshes) {
                    sm.shadow = false;
                }
            }
            dyn.groups = entry->mesh->groups;
            dyn.bounds_min = item.vac->bounds_min;
            dyn.bounds_max = item.vac->bounds_max;
            std::unique_ptr<GpuMesh> owned = models_.Scene().Upload(dyn);
            if (owned) {
                PropInstance p;
                p.name = item.name;
                p.manifest_path = item.manifest_rel;
                p.visible = false;
                p.rt_exclude = item.rt_exclude || is_dup;
                p.anim_fps = item.fps > 1e-3f ? item.fps : 29.97f;
                p.anim_start_frame = item.start_frame;
                p.anim_frame = item.start_frame;
                p.anim_frame_count = item.vac->frame_count;
                p.anim_dirty = true;
                PrepareAnimatedTangents(*item.vac, item.parsed->mesh, item.sub_mat_names, mats_cfg);
                p.sub_mat_names = std::move(item.sub_mat_names);
                if (item.parsed.use_count() > 1) {
                    p.base_vertices = std::shared_ptr<std::vector<Vertex>>(item.parsed, &item.parsed->mesh.vertices);
                } else {
                    p.base_vertices = std::make_shared<std::vector<Vertex>>(std::move(item.parsed->mesh.vertices));
                }
                p.anim_cache = std::move(item.vac);
                p.dyn_mesh = owned.get();
                p.mesh = p.dyn_mesh;
                owned_dyn_meshes_.push_back(std::move(owned));
                p.last_anim_frame = -1e9f;
                p.source_id = next_source_id_++;
                preloaded_props_[p.name] = std::move(p);
            }
            item.parsed.reset();
            if (over_budget()) return false;
        }
        st->anim_props.clear();
        st->anim_props.shrink_to_fit();
        st->stage = 4;
        return false;
    }

    if (st->stage == 4) {
        if (st->end_set_only) {
            auto saved_statics = std::move(statics_);
            auto saved_props = std::move(props_);
            auto saved_prop_by_name = std::move(prop_by_name_);
            auto saved_lights = std::move(lights_);
            auto saved_light_by_name = std::move(light_by_name_);
            auto saved_surfaces = std::move(surfaces_);
            auto saved_col_owners = std::move(col_owners_);
            const auto saved_amb_c = ambient_center_;
            const auto saved_amb_s = ambient_size_;
            const int saved_lrow = lighting_row_;
            const bool saved_bloom_ov = bloom_override_;
            const float saved_bloom_w = bloom_weight_;
            const float saved_bloom_e = bloom_extraction_;
            const float saved_bloom_s = bloom_size_;

            LoadEndSet(kEndSetGlbPath);
            end_set_active_ = false;

            statics_ = std::move(saved_statics);
            props_ = std::move(saved_props);
            prop_by_name_ = std::move(saved_prop_by_name);
            lights_ = std::move(saved_lights);
            light_by_name_ = std::move(saved_light_by_name);
            surfaces_ = std::move(saved_surfaces);
            col_owners_ = std::move(saved_col_owners);
            ambient_center_ = saved_amb_c;
            ambient_size_ = saved_amb_s;
            lighting_row_ = saved_lrow;
            bloom_override_ = saved_bloom_ov;
            bloom_weight_ = saved_bloom_w;
            bloom_extraction_ = saved_bloom_e;
            bloom_size_ = saved_bloom_s;

            CancelAsyncPreload();
            LogInfo("concept: background end-set preload complete (end_props={})", end_section_.props.size());
            return true;
        }
        LoadEndSet(kEndSetGlbPath);
        end_set_active_ = false;
        st->stage = 5;
        return false;
    }

    if (st->stage == 5) {
        statics_.clear();
        props_.clear();
        prop_by_name_.clear();
        lights_.clear();
        light_by_name_.clear();
        collision_.Clear();
        surfaces_.clear();
        col_owners_.clear();
        st->main_next_lid = 0xC0CE1000ull;
        open_set_loaded_ = LoadOpenSet(kOpenSetGlbPath, kOpenSetLightsPath, st->main_next_lid);
        st->stage = 6;
        return false;
    }

    if (st->stage == 6) {
        set_1e_loaded_ = LoadSet1E(kSet1EGlbPath, st->main_next_lid);
        swarm_decals_loaded_ = LoadSwarmDecals(kSwarmDecalsGlbPath);
        LoadSwarm();
        st->stage = 7;
        return false;
    }

    if (st->stage == 7) {
        toy_set_loaded_ = LoadToySet(kToySetGlbPath, kToySetLightsPath, st->main_next_lid);
        st->stage = 8;
        return false;
    }

    if (st->stage == 8) {
        LoadSceneJson(true);
        st->stage = 9;
        CancelAsyncPreload();
        LogInfo("concept: async preload complete (main_props={}, end_props={}, preloaded_anim={})",
                main_section_.props.size(), end_section_.props.size(), preloaded_props_.size());
        return true;
    }

    CancelAsyncPreload();
    return true;
}

}
