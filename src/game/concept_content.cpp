#include "game/concept_content.h"

#include <stb_image.h>
#include <zlib.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <fstream>
#include <memory>
#include <optional>
#include <unordered_map>

#include "engine/assets/fmdl.h"
#include "engine/assets/ftex.h"
#include "engine/core/json.h"
#include "engine/core/log.h"
#include "engine/fs/vfs.h"
#include "engine/platform/os.h"
#include "game/concept_loop.h"

namespace pt::game {
namespace {

struct NativeSource {
    const char* fmdl;
    const char* package;
    std::array<int, 2> meshes;
};
constexpr const char* kHallway = "/Assets/sh/level/promotion/pt_2014/hallway/pt14_hallway.fpk";
constexpr const char* kResident = "/Assets/sh/pack/resident.fpk";
constexpr NativeSource kNatives[] = {
    {"/Assets/sh/environ/object/shsb/house/shsb_hous001/scenes/shsb_hous001_door001.fmdl", kHallway, {1, -1}},
    {"/Assets/sh/environ/object/shsb/house/shsb_hous001/scenes/hous001_door001.fmdl", kHallway, {1, -1}},
    {"/Assets/sh/environ/object/shsb/house/shsb_hous001/scenes/shsb_hous001.fmdl", kHallway, {13, -1}},
    {"/Assets/sh/environ/object/shsb/picture/shsb_pctr001/scenes/shsb_pctr001.fmdl", kHallway, {0, -1}},
    {"/Assets/sh/chara/plr/Scenes/plr0_main0_def.fmdl", "/Assets/sh/level_asset/chara/player/game_object/plparts_normal.fpk", {78, -1}},
    {"/Assets/sh/chara/och/Scenes/och0_main0_def.fmdl", kHallway, {0, -1}},
    {"/Assets/sh/chara/hsh/Scenes/hsh0_main0_def.fmdl", kResident, {0, 1}},
};

std::unordered_map<std::string, std::vector<Vertex>> g_meshes;
const QarArchive* g_textures = nullptr;

const std::vector<Vertex>* FindNative(const std::string& name) {
    const auto it = g_meshes.find(name);
    return it == g_meshes.end() ? nullptr : &it->second;
}

constexpr uint16_t kNoNative = 0xFFFF;
constexpr size_t kMatrixFloats = 12;

struct Posed {
    glm::dvec3 position, normal;
};

Posed Pose(const Vertex& v, const float* matrices, uint32_t bones) {
    double m[kMatrixFloats] = {};
    const auto add = [&](size_t bone, double weight) {
        for (size_t i = 0; i < kMatrixFloats; ++i) m[i] += weight * matrices[bone * kMatrixFloats + i];
    };
    if (bones == 1) {
        add(0, 1.0);
    } else {
        const double total = std::max(1, v.weights[0] + v.weights[1] + v.weights[2] + v.weights[3]);
        for (int i = 0; i < 4; ++i) {
            if (v.weights[i] && v.joints[i] < bones) add(v.joints[i], v.weights[i] / total);
        }
    }
    const glm::dvec3 x(m[0], m[4], m[8]), y(m[1], m[5], m[9]), z(m[2], m[6], m[10]), t(m[3], m[7], m[11]);
    const glm::dvec3 yz = glm::cross(y, z);
    const double side = glm::dot(x, yz) < 0.0 ? -1.0 : 1.0;
    const glm::dvec3 n = side * (yz * double(v.normal.x) + glm::cross(z, x) * double(v.normal.y) + glm::cross(x, y) * double(v.normal.z));
    const double length = glm::length(n);
    return {x * double(v.position.x) + y * double(v.position.y) + z * double(v.position.z) + t, length > 0.0 ? n / length : glm::dvec3(0, 0, 1)};
}

glm::vec3 OctahedralNormal(int u, int w) {
    glm::vec3 n(u / 2047.0f, w / 2047.0f, 0.0f);
    n.z = 1.0f - std::abs(n.x) - std::abs(n.y);
    if (n.z < 0.0f) {
        const float x = n.x;
        n.x = (1.0f - std::abs(n.y)) * (x >= 0.0f ? 1.0f : -1.0f);
        n.y = (1.0f - std::abs(x)) * (n.y >= 0.0f ? 1.0f : -1.0f);
    }
    return glm::normalize(n);
}

glm::vec3 Around(glm::vec3 axis, glm::vec3 local) {
    const float sign = std::copysign(1.0f, axis.z);
    const float a = -1.0f / (sign + axis.z);
    const float b = axis.x * axis.y * a;
    return local.x * glm::vec3(1.0f + sign * axis.x * axis.x * a, sign * b, -sign * axis.x) +
           local.y * glm::vec3(b, sign + axis.y * axis.y * a, -axis.y) + local.z * axis;
}

std::optional<std::vector<uint8_t>> Inflate(std::span<const uint8_t> stored, size_t size) {
    std::vector<uint8_t> raw(size);
    uLongf length = static_cast<uLongf>(size);
    if (uncompress(raw.data(), &length, stored.data(), static_cast<uLong>(stored.size())) != Z_OK || length != size) return std::nullopt;
    return raw;
}

struct NativePart {
    const std::vector<Vertex>* mesh = nullptr;
    uint32_t first = 0;
    uint32_t bones = 0;
    std::vector<uint16_t> map;
    std::vector<float> matrices;
};

bool ReadNativeParts(std::span<const uint8_t> raw, const VertexAnimCache& cache, std::vector<NativePart>& parts) {
    const auto take = [&](void* to, size_t size) {
        if (raw.size() < size) return false;
        std::memcpy(to, raw.data(), size);
        raw = raw.subspan(size);
        return true;
    };
    uint32_t count = 0;
    if (!take(&count, sizeof(count)) || count > 64) return false;
    for (uint32_t i = 0; i < count; ++i) {
        NativePart part;
        uint32_t length = 0, vertices = 0;
        if (!take(&length, sizeof(length)) || length > raw.size()) return false;
        std::string name(length, '\0');
        if (!take(name.data(), length) || !take(&part.first, 4) || !take(&vertices, 4) || !take(&part.bones, 4)) return false;
        if (part.first > cache.vertex_count || vertices > cache.vertex_count - part.first || !part.bones || part.bones > 256) return false;
        part.map.resize(vertices);
        part.matrices.resize(size_t{cache.frame_count} * part.bones * kMatrixFloats);
        if (!take(part.map.data(), vertices * sizeof(uint16_t)) || !take(part.matrices.data(), part.matrices.size() * sizeof(float))) return false;
        part.mesh = FindNative(name);
        if (!part.mesh) {
            LogWarn("concept: {} is not in this copy of the game", name);
            return false;
        }
        for (const uint16_t v : part.map) {
            if (v != kNoNative && v >= part.mesh->size()) return false;
        }
        parts.push_back(std::move(part));
    }
    return true;
}

struct Glb {
    std::vector<uint8_t>& bytes;
    json::Value doc;
    size_t bin = 0;

    std::span<uint8_t> View(int index) {
        const json::Value* views = doc.Find("bufferViews");
        const json::Value* view = views && index >= 0 ? views->At(static_cast<size_t>(index)) : nullptr;
        if (!view) return {};
        const auto offset = static_cast<size_t>(view->Number("byteOffset", 0));
        const auto length = static_cast<size_t>(view->Number("byteLength", 0));
        if (offset > bytes.size() - bin || length > bytes.size() - bin - offset) return {};
        return std::span(bytes).subspan(bin + offset, length);
    }
    std::span<uint8_t> Floats(int index, size_t components, size_t count) {
        const json::Value* accessors = doc.Find("accessors");
        const json::Value* accessor = accessors && index >= 0 ? accessors->At(static_cast<size_t>(index)) : nullptr;
        if (!accessor || accessor->Number("componentType", 0) != 5126 || accessor->Number("count", 0) != double(count)) return {};
        const auto view = View(static_cast<int>(accessor->Number("bufferView", -1)));
        const auto offset = static_cast<size_t>(accessor->Number("byteOffset", 0));
        const size_t size = count * components * sizeof(float);
        return offset <= view.size() && size <= view.size() - offset ? view.subspan(offset, size) : std::span<uint8_t>{};
    }
};

template <typename T>
std::vector<T> Copy(std::span<const uint8_t> bytes) {
    std::vector<T> out(bytes.size() / sizeof(T));
    std::memcpy(out.data(), bytes.data(), out.size() * sizeof(T));
    return out;
}

bool RestoreMesh(Glb& glb, const json::Value& part) {
    const std::vector<Vertex>* mesh = FindNative(part.String("native"));
    const auto index = [&](const char* key) { return static_cast<int>(part.Number(key, -1)); };
    const auto map = Copy<uint16_t>(glb.View(index("map")));
    const auto matrices = Copy<float>(glb.View(index("matrices")));
    const json::Value* uv = part.Find("uv_matrix");
    if (!mesh || map.empty() || matrices.empty() || matrices.size() % kMatrixFloats || (uv && uv->Size() != 6)) return false;
    const auto bones = static_cast<uint32_t>(matrices.size() / kMatrixFloats);
    const auto positions = glb.Floats(index("position"), 3, map.size());
    const auto normals = glb.Floats(index("normal"), 3, map.size());
    const auto uvs = glb.Floats(index("uv"), 2, map.size());
    if (positions.empty() || normals.empty() || (uv && uvs.empty())) return false;
    const auto add = [](std::span<uint8_t> data, size_t at, double value) {
        float stored;
        std::memcpy(&stored, data.data() + at * sizeof(float), sizeof(float));
        stored = static_cast<float>(stored + value);
        std::memcpy(data.data() + at * sizeof(float), &stored, sizeof(float));
    };
    for (size_t v = 0; v < map.size(); ++v) {
        if (map[v] == kNoNative) continue;
        if (map[v] >= mesh->size()) return false;
        const Vertex& from = (*mesh)[map[v]];
        const Posed posed = Pose(from, matrices.data(), bones);
        for (int c = 0; c < 3; ++c) {
            add(positions, v * 3 + c, posed.position[c]);
            add(normals, v * 3 + c, posed.normal[c]);
        }
        for (size_t c = 0; uv && c < 2; ++c) {
            add(uvs, v * 2 + c, uv->At(c * 3)->number * from.uv0.x + uv->At(c * 3 + 1)->number * from.uv0.y + uv->At(c * 3 + 2)->number);
        }
    }
    return true;
}

struct Picture {
    size_t width = 0, height = 0;
    std::vector<uint8_t> rgba;
};

void Resize(Picture& p, size_t width, size_t height) {
    while (p.width >= width * 2 && p.height >= height * 2) {
        const size_t w = p.width / 2, h = p.height / 2;
        for (size_t y = 0; y < h; ++y) {
            for (size_t x = 0; x < w; ++x) {
                const uint8_t* a = &p.rgba[(y * 2 * p.width + x * 2) * 4];
                const uint8_t* b = a + p.width * 4;
                for (size_t c = 0; c < 4; ++c) p.rgba[(y * w + x) * 4 + c] = static_cast<uint8_t>((a[c] + a[c + 4] + b[c] + b[c + 4] + 2) / 4);
            }
        }
        p.width = w;
        p.height = h;
    }
    if (p.width == width && p.height == height) {
        p.rgba.resize(width * height * 4);
        return;
    }
    struct Tap {
        size_t a, b;
        float t;
    };
    const auto taps = [](size_t from, size_t to) {
        std::vector<Tap> out(to);
        for (size_t i = 0; i < to; ++i) {
            const double at = std::clamp((i + 0.5) * double(from) / double(to) - 0.5, 0.0, double(from - 1));
            const auto a = static_cast<size_t>(at);
            out[i] = {a, std::min(a + 1, from - 1), static_cast<float>(at - double(a))};
        }
        return out;
    };
    const auto across = taps(p.width, width), down = taps(p.height, height);
    std::vector<uint8_t> out(width * height * 4);
    for (size_t y = 0; y < height; ++y) {
        const uint8_t* a = &p.rgba[down[y].a * p.width * 4];
        const uint8_t* b = &p.rgba[down[y].b * p.width * 4];
        for (size_t x = 0; x < width; ++x) {
            const Tap& tap = across[x];
            for (size_t c = 0; c < 4; ++c) {
                const float top = a[tap.a * 4 + c] + (a[tap.b * 4 + c] - a[tap.a * 4 + c]) * tap.t;
                const float low = b[tap.a * 4 + c] + (b[tap.b * 4 + c] - b[tap.a * 4 + c]) * tap.t;
                out[(y * width + x) * 4 + c] = static_cast<uint8_t>(top + (low - top) * down[y].t + 0.5f);
            }
        }
    }
    p = {width, height, std::move(out)};
}

bool RestorePicture(Glb& glb, const json::Value& part) {
    const auto width = static_cast<size_t>(part.Number("width", 0)), height = static_cast<size_t>(part.Number("height", 0));
    const auto channels = static_cast<size_t>(part.Number("channels", 0));
    const json::Value* weights = part.Find("weights");
    const json::Value* order = part.Find("delta_channels");
    const auto out = glb.View(static_cast<int>(part.Number("view", -1)));
    constexpr size_t kTerms = 6, kHeader = 18;
    if (!width || !height || width > 8192 || height > 8192 || channels < 3 || channels > 4 || !weights || weights->Size() != channels * kTerms ||
        !order || order->Size() > 3 || out.size() != kHeader + width * height * channels) return false;
    Picture from;
    if (const std::string path = part.String("texture"); !path.empty()) {
        FtexTexture ftex;
        if (!g_textures || !LoadFtex(*g_textures, path, ftex) || !DecodeFtexLevel(ftex, 0, from.rgba)) {
            LogWarn("concept: {} is not in this copy of the game", path);
            return false;
        }
        from.width = ftex.width;
        from.height = ftex.height;
        Resize(from, width, height);
    }
    struct Free {
        void operator()(unsigned char* p) const { stbi_image_free(p); }
    };
    std::unique_ptr<unsigned char, Free> delta;
    if (order->Size()) {
        const auto stored = glb.View(static_cast<int>(part.Number("delta", -1)));
        int w = 0, h = 0, n = 0;
        if (!stored.empty()) delta.reset(stbi_load_from_memory(stored.data(), static_cast<int>(stored.size()), &w, &h, &n, 3));
        if (!delta || size_t(w) != width || size_t(h) != height) return false;
    }
    std::array<int, 4> delta_of{-1, -1, -1, -1};
    for (size_t i = 0; i < order->Size(); ++i) {
        const double c = order->At(i)->number;
        if (c < 0 || c >= double(channels)) return false;
        delta_of[static_cast<size_t>(c)] = static_cast<int>(i);
    }
    std::array<std::array<std::array<float, 256>, 4>, 4> table;
    std::array<float, 4> tilt{};
    for (size_t c = 0; c < channels; ++c) {
        const auto weight = [&](size_t term) { return static_cast<float>(weights->At(c * kTerms + term)->number); };
        for (size_t i = 0; i < 4; ++i) {
            for (size_t v = 0; v < 256; ++v) table[c][i][v] = weight(i) * float(v) + (i ? 0.0f : weight(5) + 0.5f);
        }
        tilt[c] = weight(4);
    }
    const bool tilted = std::any_of(tilt.begin(), tilt.end(), [](float v) { return v != 0.0f; });
    std::fill_n(out.data(), kHeader, uint8_t{0});
    out[2] = 2;
    out[12] = static_cast<uint8_t>(width);
    out[13] = static_cast<uint8_t>(width >> 8);
    out[14] = static_cast<uint8_t>(height);
    out[15] = static_cast<uint8_t>(height >> 8);
    out[16] = static_cast<uint8_t>(channels * 8);
    out[17] = channels == 4 ? 0x28 : 0x20;
    uint8_t* to = out.data() + kHeader;
    static constexpr uint8_t kBlack[4] = {};
    const uint8_t* source = from.rgba.empty() ? kBlack : from.rgba.data();
    const uint8_t* change = delta.get();
    for (size_t i = 0; i < width * height; ++i, to += channels) {
        float z = 0.0f;
        if (tilted) {
            const float x = source[3] / 127.5f - 1.0f, y = source[1] / 127.5f - 1.0f;
            z = 127.5f + 127.5f * std::sqrt(std::max(0.0f, 1.0f - x * x - y * y));
        }
        for (size_t c = 0; c < channels; ++c) {
            float value = table[c][0][source[0]] + table[c][1][source[1]] + table[c][2][source[2]] + table[c][3][source[3]] + tilt[c] * z;
            if (delta_of[c] >= 0) value += change[delta_of[c]] - 128.0f;
            to[c < 3 ? 2 - c : 3] = static_cast<uint8_t>(std::clamp(value, 0.0f, 255.0f));
        }
        if (!from.rgba.empty()) source += 4;
        if (change) change += 3;
    }
    return true;
}

}

void LoadConceptNatives(Vfs& vfs) {
    g_textures = &vfs.Textures();
    for (const NativeSource& source : kNatives) {
        const std::string path = source.fmdl;
        if (FindNative(std::format("{}#{}", path, source.meshes[0]))) continue;
        auto bytes = vfs.ReadFile(path);
        if (!bytes && vfs.LoadPackage(source.package)) {
            bytes = vfs.ReadFile(path);
            vfs.UnloadPackage(source.package);
        }
        FmdlModel model;
        if (!bytes || !LoadFmdl(*bytes, path, model)) {
            LogWarn("concept: {} is not in this copy of the game", path);
            continue;
        }
        for (const int mesh : source.meshes) {
            if (mesh < 0 || size_t(mesh) >= model.meshes.size()) continue;
            const auto first = model.mesh.vertices.begin() + model.mesh.submeshes[mesh].vertex_offset;
            g_meshes[std::format("{}#{}", path, mesh)].assign(first, first + model.meshes[mesh].vertex_count);
        }
    }
}

void SetConceptNative(std::string name, std::vector<Vertex> vertices) {
    g_meshes[std::move(name)] = std::move(vertices);
}

bool RestoreConceptModel(std::vector<uint8_t>& bytes, const std::filesystem::path& folder, std::string* error) {
    const auto fail = [&](std::string_view why) {
        if (error) *error = why;
        return false;
    };
    const auto word = [&](size_t at) {
        uint32_t v = 0;
        std::memcpy(&v, bytes.data() + at, sizeof(v));
        return v;
    };
    if (bytes.size() < 28 || word(0) != 0x46546C67u) return fail("not a GLB");
    const size_t text = word(12);
    if (text > bytes.size() - 28) return fail("truncated GLB");
    Glb glb{bytes, {}, 28 + text};
    const std::string_view view(reinterpret_cast<const char*>(bytes.data() + 20), text);
    if (view.find("\"pt_restore\"") == view.npos) return true;
    if (!json::Parse(view, glb.doc, error)) return false;
    const json::Value* extras = glb.doc.Find("extras");
    const json::Value* restore = extras ? extras->Find("pt_restore") : nullptr;
    const json::Value* buffers = glb.doc.Find("buffers");
    if (!restore || !buffers || buffers->Size() != 1) return fail("damaged restore list");
    const auto length = static_cast<size_t>(buffers->At(0)->Number("byteLength", 0));
    if (length > (size_t{1} << 31) || length < bytes.size() - glb.bin) return fail("damaged buffer length");
    bytes.resize(glb.bin + length);
    const auto put = [&](size_t at, size_t value) {
        const auto v = static_cast<uint32_t>(value);
        std::memcpy(bytes.data() + at, &v, sizeof(v));
    };
    put(8, bytes.size());
    put(20 + text, length);
    if (const json::Value* meshes = restore->Find("meshes")) {
        for (const json::Value& part : meshes->array) {
            if (!RestoreMesh(glb, part)) return fail("cannot restore " + part.String("native"));
        }
    }
    if (const json::Value* pictures = restore->Find("pictures")) {
        for (const json::Value& part : pictures->array) {
            if (!RestorePicture(glb, part)) return fail("cannot restore picture " + part.String("name"));
        }
    }
    if (const json::Value* files = restore->Find("files")) {
        for (const json::Value& part : files->array) {
            const auto room = glb.View(static_cast<int>(part.Number("view", -1)));
            std::ifstream in(folder / os::PathFromUtf8(part.String("name")), std::ios::binary);
            if (room.empty() || !in.read(reinterpret_cast<char*>(room.data()), static_cast<std::streamsize>(room.size()))) {
                return fail("cannot read " + part.String("name"));
            }
        }
    }
    return true;
}

bool ReadConceptFrames(std::istream& stream, uint64_t available, VertexAnimCache& out) {
    struct {
        float origin[3];
        float step;
        uint32_t block, native_size, native_stored;
    } head;
    if (available < sizeof(head) || !stream.read(reinterpret_cast<char*>(&head), sizeof(head)) || !head.block || head.block > 4096) return false;
    available -= sizeof(head);
    const size_t vertices = out.vertex_count;
    if (vertices > (1u << 24) || out.frame_count > (1u << 16) || head.native_stored > available || head.native_size > (1u << 28)) return false;
    available -= head.native_stored;
    std::vector<uint8_t> stored(head.native_stored);
    std::vector<NativePart> parts;
    if (head.native_stored) {
        if (!stream.read(reinterpret_cast<char*>(stored.data()), head.native_stored)) return false;
        const auto raw = Inflate(stored, head.native_size);
        if (!raw || !ReadNativeParts(*raw, out, parts)) return false;
    }
    out.frames.resize(vertices * out.frame_count * 6);
    std::vector<uint16_t> now(vertices * 5);
    for (uint32_t first = 0; first < out.frame_count; first += head.block) {
        const size_t frames = std::min(head.block, out.frame_count - first);
        uint32_t size = 0;
        if (available < sizeof(size) || !stream.read(reinterpret_cast<char*>(&size), sizeof(size)) || size > available - sizeof(size)) return false;
        available -= sizeof(size) + size;
        stored.resize(size);
        if (!stream.read(reinterpret_cast<char*>(stored.data()), size)) return false;
        const size_t plane = frames * vertices;
        const auto raw = Inflate(stored, plane * 10);
        if (!raw) return false;
        for (size_t f = 0; f < frames; ++f) {
            for (size_t c = 0; c < 5; ++c) {
                const uint8_t* lo = raw->data() + (c * 2 * frames + f) * vertices;
                const uint8_t* hi = lo + plane;
                uint16_t* value = now.data() + c * vertices;
                uint16_t before = 0;
                for (size_t v = 0; v < vertices; ++v) {
                    const uint32_t z = lo[v] | static_cast<uint32_t>(hi[v]) << 8;
                    const auto delta = static_cast<uint16_t>((z >> 1) ^ (0u - (z & 1u)));
                    before = value[v] = static_cast<uint16_t>((f ? value[v] : before) + delta);
                }
            }
            float* const frame = out.frames.data() + (first + f) * vertices * 6;
            const auto normal = [&](size_t v) {
                const auto u = static_cast<int16_t>(now[3 * vertices + v]);
                return u > 2047 ? glm::vec3(0.0f) : OctahedralNormal(u, static_cast<int16_t>(now[4 * vertices + v]));
            };
            for (size_t v = 0; v < vertices; ++v) {
                float* to = frame + v * 6;
                for (size_t c = 0; c < 3; ++c) to[c] = head.origin[c] + head.step * now[c * vertices + v];
                const glm::vec3 n = normal(v);
                std::memcpy(to + 3, &n, sizeof(n));
            }
            for (const NativePart& part : parts) {
                const float* matrices = part.matrices.data() + (first + f) * part.bones * kMatrixFloats;
                for (size_t i = 0; i < part.map.size(); ++i) {
                    if (part.map[i] == kNoNative) continue;
                    const size_t v = part.first + i;
                    const Posed posed = Pose((*part.mesh)[part.map[i]], matrices, part.bones);
                    float* to = frame + v * 6;
                    for (int c = 0; c < 3; ++c) {
                        to[c] = static_cast<float>(posed.position[c] + double(head.step) * static_cast<int16_t>(now[c * vertices + v]));
                    }
                    const glm::vec3 n = Around(glm::vec3(posed.normal), normal(v));
                    std::memcpy(to + 3, &n, sizeof(n));
                }
            }
        }
    }
    return true;
}

}
