#include "game/survival/survival_finish.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <unordered_map>
#include <utility>

#include <glm/glm.hpp>
#include <stb_image.h>
#define STB_DXT_STATIC
#define STB_DXT_IMPLEMENTATION
#include <stb_dxt.h>

#include "engine/core/log.h"
#include "engine/core/parallel_for.h"
#include "engine/fs/mods.h"
#include "engine/render/texture_manager.h"
#include "game/survival/survival_finish_looks.h"

namespace pt::game {

struct FinishRaster {
    struct Texel {
        int32_t tri = -1;
        uint16_t w0 = 0, w1 = 0;
        uint8_t edge = 255;
        uint8_t cave = 255;
        uint8_t shade = 128;
        uint8_t grain = 128;
        uint8_t normal_x = 128, normal_y = 128;
    };
    uint32_t size = 0;
    std::vector<Texel> texels;
    std::vector<FinishZone> zone;
    std::vector<glm::vec3> face;
    std::vector<glm::vec2> texel_mm;
    std::array<FinishPanel, static_cast<size_t>(FinishZone::Count)> panel;
    glm::vec2 length{0.0f, 1.0f};
};

namespace {

constexpr float kReach = 8.0f;
constexpr int kPadding = 8;
constexpr uint64_t kBudget = 192ull << 20;
constexpr std::chrono::seconds kRasterLife{15};

struct Image {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
    const uint8_t* At(uint32_t x, uint32_t y, uint32_t size) const {
        const size_t sx = static_cast<size_t>(x) * static_cast<size_t>(width) / size, sy = static_cast<size_t>(y) * static_cast<size_t>(height) / size;
        return &rgba[(sy * static_cast<size_t>(width) + sx) * 4];
    }
};

Image LoadImage(const std::string& path) {
    Image out;
    if (path.empty()) return out;
    const auto bytes = mods::ReadOverride(path + ".png");
    if (!bytes) return out;
    int channels = 0;
    if (stbi_uc* px = stbi_load_from_memory(bytes->data(), static_cast<int>(bytes->size()), &out.width, &out.height, &channels, 4)) {
        out.rgba.assign(px, px + static_cast<size_t>(out.width) * static_cast<size_t>(out.height) * 4);
        stbi_image_free(px);
    }
    return out;
}

FinishZone ZoneOf(int gun, uint8_t part, uint8_t channel, const glm::vec3& c) {
    if (channel == 1) return part == 1 || (gun >= 4 && c.z > 100.0f) ? FinishZone::Forend : FinishZone::Grip;
    if (channel == 2 || part >= 2) return FinishZone::Small;
    switch (gun) {
    case 1: return part == 1 ? FinishZone::Slide : FinishZone::Frame;
    case 2:
        if (part == 1 || c.z < -200.0f) return FinishZone::Small;
        return c.z > 158.0f ? FinishZone::Barrel : c.y < 10.0f ? FinishZone::Frame : FinishZone::Slide;
    case 3:
        if (part == 1) return FinishZone::Cylinder;
        return c.z > 38.0f && c.y > 28.0f ? FinishZone::Slide : c.y < 8.0f ? FinishZone::Frame : FinishZone::Barrel;
    case 4:
        if (c.z < -200.0f) return FinishZone::Small;
        return part == 1 ? FinishZone::Frame : c.z > 150.0f ? FinishZone::Barrel : c.y < 10.0f ? FinishZone::Frame : FinishZone::Slide;
    default: return part == 1 ? FinishZone::Barrel : c.y < 8.0f ? FinishZone::Frame : FinishZone::Slide;
    }
}

glm::vec2 Unrolled(int gun, FinishZone zone, const glm::vec3& p, const glm::vec3& face) {
    if (zone == FinishZone::Barrel && gun != 3) {
        const float side = gun == 5 ? (p.x < 0.0f ? -10.4f : 10.4f) : 0.0f;
        const float up = gun == 2 ? 58.0f : gun == 4 ? 58.8f : 66.0f;
        const glm::vec2 d(p.x - side, p.y - up);
        const float r = glm::length(d);
        if (r > 5.0f && r < 16.0f) return {p.z, std::atan2(d.x, d.y) * 11.0f};
    }
    const glm::vec3 a = glm::abs(face);
    if (a.x >= a.y && a.x >= a.z) return {p.z, p.y};
    if (a.y >= a.z) return {p.z, p.x};
    return {p.x, p.y};
}

void MeasureEdges(const FinishSurface& s, FinishRaster& r) {
    struct Side {
        uint64_t key;
        uint32_t tri;
        uint8_t corner;
    };
    const size_t tris = s.uv.size() / 3;
    std::unordered_map<uint64_t, uint32_t> welded;
    std::vector<uint32_t> point(s.position.size());
    for (size_t i = 0; i < s.position.size(); ++i) {
        const glm::ivec3 c = glm::ivec3(glm::round(s.position[i] * 1.0e5f)) + (1 << 20);
        const uint64_t key = static_cast<uint64_t>(c.x) << 42 | static_cast<uint64_t>(c.y) << 21 | static_cast<uint64_t>(c.z);
        point[i] = welded.try_emplace(key, static_cast<uint32_t>(welded.size())).first->second;
    }
    std::vector<Side> sides;
    sides.reserve(tris * 3);
    for (size_t t = 0; t < tris; ++t) {
        if (glm::dot(r.face[t], r.face[t]) < 0.5f) continue;
        for (uint8_t k = 0; k < 3; ++k) {
            const uint32_t a = point[t * 3 + k], b = point[t * 3 + (k + 1) % 3];
            sides.push_back({static_cast<uint64_t>(std::min(a, b)) << 32 | std::max(a, b), static_cast<uint32_t>(t), k});
        }
    }
    std::sort(sides.begin(), sides.end(), [](const Side& a, const Side& b) { return a.key < b.key; });

    const uint32_t half = r.size / 2;
    const size_t cells = static_cast<size_t>(half) * half;
    const glm::vec3 kNone(1.0e9f);
    std::array<std::vector<glm::vec3>, 2> seed = {std::vector<glm::vec3>(cells, kNone), std::vector<glm::vec3>(cells, kNone)};
    const auto draw = [&](const Side& side, size_t kind) {
        const size_t a = side.tri * size_t{3} + side.corner, b = side.tri * size_t{3} + (side.corner + 1u) % 3u;
        const glm::vec2 ua = s.uv[a] * static_cast<float>(half), ub = s.uv[b] * static_cast<float>(half);
        const int steps = std::clamp(static_cast<int>(glm::length(ub - ua) * 1.5f), 1, 8192);
        for (int i = 0; i <= steps; ++i) {
            const float f = static_cast<float>(i) / static_cast<float>(steps);
            const glm::ivec2 c = glm::clamp(glm::ivec2(glm::mix(ua, ub, f)), glm::ivec2(0), glm::ivec2(static_cast<int>(half) - 1));
            seed[kind][static_cast<size_t>(c.y) * half + static_cast<size_t>(c.x)] = glm::mix(s.position[a], s.position[b], f) * 1000.0f;
        }
    };
    for (size_t i = 0; i + 1 < sides.size(); ++i) {
        if (sides[i].key != sides[i + 1].key) continue;
        const Side &a = sides[i], &b = sides[i + 1];
        if (glm::dot(r.face[a.tri], r.face[b.tri]) < 0.866f) {
            const glm::vec3 other = s.position[b.tri * size_t{3} + (b.corner + 2u) % 3u] - s.position[b.tri * size_t{3} + b.corner];
            const size_t kind = glm::dot(r.face[a.tri], other) < 0.0f ? 0 : 1;
            draw(a, kind);
            draw(b, kind);
        }
        ++i;
    }

    std::vector<glm::vec3> place(cells, kNone);
    ParallelChunks(half, 32, [&](size_t, size_t begin, size_t end) {
        for (size_t y = begin; y < end; ++y) {
            for (size_t x = 0; x < half; ++x) {
                const FinishRaster::Texel& t = r.texels[y * 2 * r.size + x * 2];
                if (t.tri < 0) continue;
                const size_t k = static_cast<size_t>(t.tri) * 3;
                const float w0 = static_cast<float>(t.w0) / 65535.0f, w1 = static_cast<float>(t.w1) / 65535.0f;
                place[y * half + x] = (s.position[k] * w0 + s.position[k + 1] * w1 + s.position[k + 2] * (1.0f - w0 - w1)) * 1000.0f;
            }
        }
    });
    for (size_t kind = 0; kind < 2; ++kind) {
        std::vector<glm::vec3> next(cells);
        for (int step = 64; step > 0; step /= 2) {
            ParallelChunks(half, 32, [&](size_t, size_t begin, size_t end) {
                for (size_t y = begin; y < end; ++y) {
                    for (size_t x = 0; x < half; ++x) {
                        const size_t i = y * half + x;
                        glm::vec3 best = seed[kind][i];
                        if (place[i].x < 1.0e8f) {
                            float closest = best.x < 1.0e8f ? glm::distance(best, place[i]) : 1.0e9f;
                            for (int dy = -step; dy <= step; dy += step) {
                                for (int dx = -step; dx <= step; dx += step) {
                                    const int64_t nx = static_cast<int64_t>(x) + dx, ny = static_cast<int64_t>(y) + dy;
                                    if (nx < 0 || ny < 0 || nx >= half || ny >= half) continue;
                                    const glm::vec3& other = seed[kind][static_cast<size_t>(ny) * half + static_cast<size_t>(nx)];
                                    if (other.x > 1.0e8f) continue;
                                    const float d = glm::distance(other, place[i]);
                                    if (d < closest) {
                                        closest = d;
                                        best = other;
                                    }
                                }
                            }
                        }
                        next[i] = best;
                    }
                }
            });
            seed[kind].swap(next);
        }
    }
    ParallelChunks(r.size, 32, [&](size_t, size_t begin, size_t end) {
        for (size_t y = begin; y < end; ++y) {
            for (size_t x = 0; x < r.size; ++x) {
                FinishRaster::Texel& t = r.texels[y * r.size + x];
                if (t.tri < 0) continue;
                const size_t k = static_cast<size_t>(t.tri) * 3, cell = y / 2 * half + x / 2;
                const float w0 = static_cast<float>(t.w0) / 65535.0f, w1 = static_cast<float>(t.w1) / 65535.0f;
                const glm::vec3 at = (s.position[k] * w0 + s.position[k + 1] * w1 + s.position[k + 2] * (1.0f - w0 - w1)) * 1000.0f;
                const auto stored = [&](const glm::vec3& from) {
                    return static_cast<uint8_t>(from.x > 1.0e8f ? 255.0f : std::min(255.0f, glm::distance(from, at) / kReach * 255.0f + 0.5f));
                };
                t.edge = stored(seed[0][cell]);
                t.cave = stored(seed[1][cell]);
            }
        }
    });
}

std::shared_ptr<const FinishRaster> MakeRaster(const FinishSurface& s) {
    auto out = std::make_shared<FinishRaster>();
    FinishRaster& r = *out;
    const Image base = LoadImage(s.base_path), srm = LoadImage(s.srm_path), normal = LoadImage(s.normal_path);
    r.size = std::clamp(static_cast<uint32_t>(std::max({base.width, srm.width, normal.width, 512})), 512u, 2048u);
    const uint32_t size = r.size;
    const float fs = static_cast<float>(size);
    r.texels.resize(static_cast<size_t>(size) * size);

    const size_t tris = s.uv.size() / 3;
    r.zone.resize(tris);
    r.face.resize(tris, glm::vec3(0.0f));
    r.texel_mm.resize(tris, glm::vec2(1.0f));
    r.length = {1.0e9f, -1.0e9f};
    std::array<std::vector<glm::vec3>, static_cast<size_t>(FinishZone::Count)> flats;
    for (size_t t = 0; t < tris; ++t) {
        const glm::vec3 &a = s.position[t * 3], &b = s.position[t * 3 + 1], &c = s.position[t * 3 + 2];
        const glm::vec3 centre = (a + b + c) * (1000.0f / 3.0f), cross = glm::cross(b - a, c - a);
        const float area = glm::length(cross);
        r.zone[t] = ZoneOf(s.gun, s.part[t], s.channel[t], centre);
        if (area > 1.0e-14f) r.face[t] = cross / area;
        const glm::vec2 u1 = (s.uv[t * 3 + 1] - s.uv[t * 3]) * fs, u2 = (s.uv[t * 3 + 2] - s.uv[t * 3]) * fs;
        const float det = u1.x * u2.y - u2.x * u1.y;
        if (std::abs(det) > 1.0e-6f) {
            const glm::vec3 du = ((b - a) * u2.y - (c - a) * u1.y) / det, dv = ((c - a) * u1.x - (b - a) * u2.x) / det;
            r.texel_mm[t] = {std::max(1.0e-3f, glm::length(du) * 1000.0f), std::max(1.0e-3f, glm::length(dv) * 1000.0f)};
        }
        const FinishZone z = r.zone[t];
        if (z == FinishZone::Slide || z == FinishZone::Barrel) r.length = {std::min(r.length.x, centre.z), std::max(r.length.y, centre.z)};
        if (std::abs(r.face[t].x) > 0.9f) flats[static_cast<size_t>(z)].emplace_back(centre.z, centre.y, area);
    }
    for (size_t z = 0; z < flats.size(); ++z) {
        std::vector<glm::vec3>& f = flats[z];
        float total = 0.0f;
        for (const glm::vec3& v : f) total += v.z;
        if (total <= 0.0f) continue;
        const auto span = [&](int axis) {
            std::sort(f.begin(), f.end(), [axis](const glm::vec3& a, const glm::vec3& b) { return a[axis] < b[axis]; });
            float sum = 0.0f, lo = f.front()[axis], hi = f.back()[axis];
            for (const glm::vec3& v : f) {
                if (sum < 0.05f * total) lo = v[axis];
                sum += v.z;
                if (sum < 0.95f * total) hi = v[axis];
            }
            return glm::vec2(lo, hi);
        };
        const glm::vec2 along = span(0), up = span(1);
        r.panel[z] = {{0.5f * (along.x + along.y), 0.5f * (up.x + up.y)}, {0.5f * (along.y - along.x), 0.5f * (up.y - up.x)}};
    }

    std::vector<uint32_t> front;
    for (size_t t = 0; t < tris; ++t) {
        const glm::vec2 a = s.uv[t * 3] * fs, b = s.uv[t * 3 + 1] * fs, c = s.uv[t * 3 + 2] * fs;
        const float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
        if (std::abs(area) < 1.0e-8f) continue;
        const int last = static_cast<int>(size) - 1;
        const int x0 = std::max(0, static_cast<int>(std::floor(std::min({a.x, b.x, c.x})))), x1 = std::min(last, static_cast<int>(std::ceil(std::max({a.x, b.x, c.x}))));
        const int y0 = std::max(0, static_cast<int>(std::floor(std::min({a.y, b.y, c.y})))), y1 = std::min(last, static_cast<int>(std::ceil(std::max({a.y, b.y, c.y}))));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const glm::vec2 p(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
                const float w0 = ((b.x - p.x) * (c.y - p.y) - (c.x - p.x) * (b.y - p.y)) / area;
                const float w1 = ((c.x - p.x) * (a.y - p.y) - (a.x - p.x) * (c.y - p.y)) / area;
                if (w0 < -1.0e-4f || w1 < -1.0e-4f || w0 + w1 > 1.0001f) continue;
                FinishRaster::Texel& to = r.texels[static_cast<size_t>(y) * size + static_cast<size_t>(x)];
                if (to.tri < 0) front.push_back(static_cast<uint32_t>(y) * size + static_cast<uint32_t>(x));
                to.tri = static_cast<int32_t>(t);
                to.w0 = static_cast<uint16_t>(std::clamp(w0, 0.0f, 1.0f) * 65535.0f);
                to.w1 = static_cast<uint16_t>(std::clamp(w1, 0.0f, 1.0f) * 65535.0f);
            }
        }
    }

    struct Mean {
        double luma = 0.0, rough = 0.0;
        size_t n = 0;
    };
    std::array<Mean, 3> mean;
    const auto luma = [](const uint8_t* c) { return 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2]; };
    for (const uint32_t i : front) {
        const uint32_t x = i % size, y = i / size;
        Mean& m = mean[s.channel[static_cast<size_t>(r.texels[i].tri)]];
        if (!base.rgba.empty()) m.luma += luma(base.At(x, y, size));
        if (!srm.rgba.empty()) m.rough += srm.At(x, y, size)[1];
        ++m.n;
    }
    for (Mean& m : mean) {
        m.luma = std::max(1.0, m.luma / static_cast<double>(std::max<size_t>(m.n, 1)));
        m.rough /= static_cast<double>(std::max<size_t>(m.n, 1));
    }
    for (const uint32_t i : front) {
        const uint32_t x = i % size, y = i / size;
        FinishRaster::Texel& t = r.texels[i];
        const Mean& m = mean[s.channel[static_cast<size_t>(t.tri)]];
        if (!base.rgba.empty()) t.shade = static_cast<uint8_t>(std::clamp(luma(base.At(x, y, size)) / static_cast<float>(m.luma) * 128.0f, 0.0f, 255.0f));
        if (!srm.rgba.empty()) t.grain = static_cast<uint8_t>(std::clamp((static_cast<float>(srm.At(x, y, size)[1]) - static_cast<float>(m.rough)) * 0.5f + 128.0f, 0.0f, 255.0f));
        if (!normal.rgba.empty()) {
            const uint8_t* n = normal.At(x, y, size);
            t.normal_x = n[3];
            t.normal_y = n[1];
        }
    }
    MeasureEdges(s, r);

    for (int pass = 0; pass < kPadding; ++pass) {
        std::vector<uint32_t> grown;
        for (const uint32_t i : front) {
            const uint32_t x = i % size, y = i / size;
            const auto grow = [&](bool inside, uint32_t to) {
                if (!inside || r.texels[to].tri >= 0) return;
                r.texels[to] = r.texels[i];
                grown.push_back(to);
            };
            grow(x > 0, i - 1);
            grow(x + 1 < size, i + 1);
            grow(y > 0, i - size);
            grow(y + 1 < size, i + size);
        }
        front.swap(grown);
    }
    return out;
}

struct Level {
    uint32_t size = 0;
    std::vector<uint8_t> bytes;
};
struct Baked {
    gpu::Format format = gpu::Format::Undefined;
    std::vector<Level> levels;
};

float Decode(uint8_t v) {
    static const std::array<float, 256> table = [] {
        std::array<float, 256> t{};
        for (size_t i = 0; i < t.size(); ++i) {
            const float c = static_cast<float>(i) / 255.0f;
            t[i] = c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
        }
        return t;
    }();
    return table[v];
}
uint8_t Encode(float linear) {
    static const std::vector<uint8_t> table = [] {
        std::vector<uint8_t> t(4097);
        for (size_t i = 0; i < t.size(); ++i) {
            const float l = static_cast<float>(i) / 4096.0f;
            t[i] = static_cast<uint8_t>((l <= 0.0031308f ? l * 12.92f : 1.055f * std::pow(l, 1.0f / 2.4f) - 0.055f) * 255.0f + 0.5f);
        }
        return t;
    }();
    return table[static_cast<size_t>(std::clamp(linear, 0.0f, 1.0f) * 4096.0f + 0.5f)];
}

std::vector<uint8_t> Compress(const std::vector<uint8_t>& rgba, uint32_t size, gpu::Format format) {
    const uint32_t blocks = std::max(1u, size / 4);
    const size_t bytes = format == gpu::Format::Bc1RgbSrgbBlock || format == gpu::Format::Bc1RgbUnormBlock ? 8 : 16;
    std::vector<uint8_t> out(static_cast<size_t>(blocks) * blocks * bytes);
    ParallelChunks(blocks, 32, [&](size_t, size_t begin, size_t end) {
        for (size_t by = begin; by < end; ++by) {
            for (size_t bx = 0; bx < blocks; ++bx) {
                uint8_t block[64], two[32];
                for (size_t i = 0; i < 16; ++i) {
                    const size_t x = std::min<size_t>(bx * 4 + i % 4, size - 1), y = std::min<size_t>(by * 4 + i / 4, size - 1);
                    std::memcpy(block + i * 4, &rgba[(y * size + x) * 4], 4);
                    two[i * 2] = block[i * 4];
                    two[i * 2 + 1] = block[i * 4 + 1];
                }
                uint8_t* to = &out[(by * blocks + bx) * bytes];
                if (format == gpu::Format::Bc5UnormBlock) {
                    stb_compress_bc5_block(to, two);
                } else {
                    stb_compress_dxt_block(to, block, bytes == 16 ? 1 : 0, STB_DXT_HIGHQUAL);
                }
            }
        }
    });
    return out;
}

Baked MakeImage(std::vector<uint8_t> top, uint32_t size, gpu::Format format) {
    Baked out;
    out.format = format;
    const bool srgb = format == gpu::Format::Bc1RgbSrgbBlock, plain = format == gpu::Format::R8Unorm;
    for (;;) {
        if (plain) {
            std::vector<uint8_t> one(static_cast<size_t>(size) * size);
            for (size_t i = 0; i < one.size(); ++i) one[i] = top[i * 4];
            out.levels.push_back({size, std::move(one)});
            return out;
        }
        out.levels.push_back({size, Compress(top, size, format)});
        if (size == 1) return out;
        const uint32_t half = size / 2;
        std::vector<uint8_t> down(static_cast<size_t>(half) * half * 4);
        ParallelChunks(half, 16, [&](size_t, size_t begin, size_t end) {
            for (size_t y = begin; y < end; ++y) {
                for (size_t x = 0; x < half; ++x) {
                    const uint8_t* a = &top[(y * 2 * size + x * 2) * 4];
                    const uint8_t* b = a + static_cast<size_t>(size) * 4;
                    uint8_t* to = &down[(y * half + x) * 4];
                    for (size_t c = 0; c < 4; ++c) {
                        to[c] = srgb && c < 3 ? Encode((Decode(a[c]) + Decode(a[c + 4]) + Decode(b[c]) + Decode(b[c + 4])) * 0.25f)
                                              : static_cast<uint8_t>((a[c] + a[c + 4] + b[c] + b[c + 4] + 2) / 4);
                    }
                }
            }
        });
        top.swap(down);
        size = half;
    }
}

struct Result {
    Baked albedo, srm, normal, tones, glow;
    glm::vec4 records{0.0f};
    std::shared_ptr<const FinishRaster> raster;
    double ms = 0.0;
    std::atomic<bool> dropped{false};
};

void Bake(FinishSurface& s, int skin_id, Result& out) {
    const auto started = std::chrono::steady_clock::now();
    {
        std::lock_guard lock(s.raster_mutex);
        if (!s.raster) s.raster = MakeRaster(s);
        out.raster = s.raster;
    }
    if (out.dropped) return;
    const FinishRaster& r = *out.raster;
    const uint32_t size = r.size;
    const size_t texels = r.texels.size();
    std::vector<uint8_t> albedo(texels * 4), srm(texels * 4), normal(texels * 4), glow(texels * 4), tone(texels);
    std::vector<float> height(texels, 0.0f);
    constexpr size_t kRows = 64;
    constexpr size_t kTones = static_cast<size_t>(MaterialTone::Count);
    std::array<std::array<uint32_t, kTones>, kRows> counts{};
    std::array<uint8_t, kRows> glows{};
    const auto byte = [](float v) { return static_cast<uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    ParallelChunks(size, kRows, [&](size_t chunk, size_t begin, size_t end) {
        if (out.dropped) return;
        for (size_t i = begin * size; i < end * size; ++i) {
            const FinishRaster::Texel& at = r.texels[i];
            albedo[i * 4 + 3] = srm[i * 4 + 3] = 255;
            if (at.tri < 0) continue;
            const size_t tri = static_cast<size_t>(at.tri), k = tri * 3;
            const float w0 = static_cast<float>(at.w0) / 65535.0f, w1 = static_cast<float>(at.w1) / 65535.0f, w2 = 1.0f - w0 - w1;
            FinishTexel t;
            t.p = (s.position[k] * w0 + s.position[k + 1] * w1 + s.position[k + 2] * w2) * 1000.0f;
            const glm::vec3 n = s.normal[k] * w0 + s.normal[k + 1] * w1 + s.normal[k + 2] * w2;
            t.n = glm::dot(n, n) > 1.0e-8f ? glm::normalize(n) : r.face[tri];
            t.zone = r.zone[tri];
            t.q = Unrolled(s.gun, t.zone, t.p, r.face[tri]);
            t.panel = r.panel[static_cast<size_t>(t.zone)];
            t.along = std::clamp((t.p.z - r.length.x) / std::max(1.0f, r.length.y - r.length.x), 0.0f, 1.0f);
            t.edge = static_cast<float>(at.edge) * (kReach / 255.0f);
            t.cave = static_cast<float>(at.cave) * (kReach / 255.0f);
            t.shade = static_cast<float>(at.shade) / 128.0f;
            t.grain = (static_cast<float>(at.grain) - 128.0f) * (2.0f / 255.0f);
            t.side = std::abs(t.n.x);
            const FinishSample o = EvalFinish(skin_id, t);
            for (size_t c = 0; c < 3; ++c) albedo[i * 4 + c] = byte(o.colour[static_cast<glm::length_t>(c)]);
            srm[i * 4] = byte(o.specular);
            srm[i * 4 + 1] = byte(o.roughness);
            srm[i * 4 + 2] = byte(o.reflection);
            tone[i] = static_cast<uint8_t>(o.tone);
            ++counts[chunk][tone[i]];
            height[i] = o.height;
            glow[i * 4] = byte(o.glow);
            glow[i * 4 + 1] = byte(o.phase);
            if (o.glow > 0.02f) glows[chunk] = 1;
        }
    });

    if (out.dropped) return;

    ParallelChunks(size, kRows, [&](size_t, size_t begin, size_t end) {
        for (size_t y = begin; y < end; ++y) {
            for (size_t x = 0; x < size; ++x) {
                const size_t i = y * size + x;
                const FinishRaster::Texel& at = r.texels[i];
                glm::vec2 n((static_cast<float>(at.normal_x) - 127.5f) / 127.5f, (static_cast<float>(at.normal_y) - 127.5f) / 127.5f);
                if (at.tri >= 0) {
                    const auto h = [&](size_t j) { return r.texels[j].tri >= 0 ? height[j] : height[i]; };
                    const glm::vec2& mm = r.texel_mm[static_cast<size_t>(at.tri)];
                    const float hx = h(x + 1 < size ? i + 1 : i) - h(x > 0 ? i - 1 : i), hy = h(y + 1 < size ? i + size : i) - h(y > 0 ? i - size : i);
                    n += glm::vec2(-hx / (2.0f * mm.x), hy / (2.0f * mm.y)) * std::sqrt(std::max(0.05f, 1.0f - glm::dot(n, n)));
                    const float l = glm::length(n);
                    if (l > 0.92f) n *= 0.92f / l;
                }
                normal[i * 4 + 1] = byte(n.y * 0.5f + 0.5f);
                normal[i * 4 + 3] = byte(n.x * 0.5f + 0.5f);
            }
        }
    });

    std::array<std::pair<uint32_t, uint8_t>, kTones> order;
    for (size_t t = 0; t < kTones; ++t) {
        order[t] = {0u, static_cast<uint8_t>(t)};
        for (const auto& c : counts) order[t].first += c[t];
    }
    std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::array<uint8_t, kTones> slot{};
    for (size_t k = 0; k < 4; ++k) {
        out.records[static_cast<glm::length_t>(k)] = static_cast<float>(kFirstToneRecord + (order[k].first > 0 ? order[k].second : order[0].second)) / 255.0f;
        slot[order[k].second] = static_cast<uint8_t>(k);
    }
    if (order[1].first > 0) {
        const uint32_t half = size / 2;
        std::vector<uint8_t> which(static_cast<size_t>(half) * half * 4);
        for (size_t y = 0; y < half; ++y) {
            for (size_t x = 0; x < half; ++x) which[(y * half + x) * 4] = static_cast<uint8_t>(32 + 64 * slot[tone[y * 2 * size + x * 2]]);
        }
        out.tones = MakeImage(std::move(which), half, gpu::Format::R8Unorm);
    }
    out.albedo = MakeImage(std::move(albedo), size, gpu::Format::Bc1RgbSrgbBlock);
    out.srm = MakeImage(std::move(srm), size, gpu::Format::Bc1RgbUnormBlock);
    out.normal = MakeImage(std::move(normal), size, gpu::Format::Bc3UnormBlock);
    if (std::any_of(glows.begin(), glows.end(), [](uint8_t g) { return g != 0; })) out.glow = MakeImage(std::move(glow), size, gpu::Format::Bc5UnormBlock);
    out.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
}

struct Entry {
    std::shared_ptr<FinishSurface> surface;
    std::shared_ptr<Result> result;
    std::unique_ptr<ParallelTask> task;
    FinishTextures textures;
    uint64_t bytes = 0;
    std::chrono::steady_clock::time_point last_use;
    int shown = 0;
};
struct Retired {
    std::chrono::steady_clock::time_point at;
    FinishTextures textures;
};
std::unordered_map<std::string, Entry> g_made;
std::unordered_map<uint32_t, std::string> g_shown;
std::vector<Retired> g_retired;
std::vector<Entry> g_dropped;
std::unordered_map<FinishSurface*, std::pair<std::weak_ptr<FinishSurface>, std::chrono::steady_clock::time_point>> g_rasters;
uint64_t g_uploads = 0;
uint64_t g_bytes = 0;

std::string KeyOf(const FinishSurface& surface, int skin_id) {
    return std::format("{}#{}", surface.key, skin_id);
}

void Tidy(TextureManager& textures) {
    const auto now = std::chrono::steady_clock::now();
    std::erase_if(g_retired, [&](const Retired& r) {
        if (now - r.at < std::chrono::milliseconds(1500)) return false;
        for (const uint32_t t : {r.textures.albedo, r.textures.srm, r.textures.normal, r.textures.tones, r.textures.glow}) {
            if (t) textures.ReleaseModelRef(t);
        }
        return true;
    });
    std::erase_if(g_rasters, [&](const auto& kept) {
        const auto surface = kept.second.first.lock();
        if (!surface) return true;
        if (now - kept.second.second < kRasterLife) return false;
        std::unique_lock lock(surface->raster_mutex, std::try_to_lock);
        if (!lock) return false;
        surface->raster.reset();
        return true;
    });
    while (g_bytes > kBudget) {
        auto oldest = g_made.end();
        for (auto it = g_made.begin(); it != g_made.end(); ++it) {
            if (it->second.shown > 0 || !it->second.textures.albedo) continue;
            if (oldest == g_made.end() || it->second.last_use < oldest->second.last_use) oldest = it;
        }
        if (oldest == g_made.end() || now - oldest->second.last_use < std::chrono::seconds(3)) return;
        g_bytes -= oldest->second.bytes;
        g_retired.push_back({now, oldest->second.textures});
        g_made.erase(oldest);
    }
}

uint32_t Upload(TextureManager& textures, const std::string& name, const Baked& image, uint64_t& bytes) {
    if (image.levels.empty()) return 0;
    std::vector<TextureMip> mips;
    for (const Level& l : image.levels) {
        mips.push_back({l.size, l.size, l.bytes});
        bytes += l.bytes.size();
    }
    TextureManager::ModelScope scope(textures);
    const uint32_t index = textures.Create(name, image.format, mips);
    textures.AddModelRef(index);
    return index;
}

}

void PrepareFinish(const std::shared_ptr<FinishSurface>& surface, int skin_id) {
    if (!surface || surface->uv.empty() || skin_id <= 0) return;
    auto [it, fresh] = g_made.try_emplace(KeyOf(*surface, skin_id));
    if (!fresh) return;
    it->second.surface = surface;
    it->second.result = std::make_shared<Result>();
    it->second.task = std::make_unique<ParallelTask>([surface, skin_id, result = it->second.result] { Bake(*surface, skin_id, *result); });
}

void KeepPreparing(const FinishSurface& surface, int skin_id) {
    std::erase_if(g_dropped, [](const Entry& e) { return e.task->Done(); });
    for (auto it = g_made.begin(); it != g_made.end();) {
        Entry& e = it->second;
        if (!e.task || e.surface.get() != &surface || it->first == KeyOf(surface, skin_id)) {
            ++it;
            continue;
        }
        e.result->dropped = true;
        g_dropped.push_back(std::move(e));
        it = g_made.erase(it);
    }
}

void DropFinishes() {
    for (auto& [key, e] : g_made) {
        if (e.task) e.result->dropped = true;
    }
    g_dropped.clear();
    g_made.clear();
    g_shown.clear();
    g_retired.clear();
    g_rasters.clear();
    g_bytes = 0;
}

bool FinishReady(TextureManager& textures, const std::shared_ptr<FinishSurface>& surface, int skin_id, bool wait, FinishTextures& out) {
    if (!surface || surface->uv.empty() || skin_id <= 0) return false;
    PrepareFinish(surface, skin_id);
    const std::string key = KeyOf(*surface, skin_id);
    Entry& e = g_made[key];
    e.last_use = std::chrono::steady_clock::now();
    if (e.task) {
        if (wait) {
            e.task->Wait();
        } else if (!e.task->Done()) {
            return false;
        }
        const Result& r = *e.result;
        const std::string name = std::format("survival_finish_{}_{}", key, ++g_uploads);
        e.textures.albedo = Upload(textures, name + "_a", r.albedo, e.bytes);
        e.textures.srm = Upload(textures, name + "_s", r.srm, e.bytes);
        e.textures.normal = Upload(textures, name + "_n", r.normal, e.bytes);
        e.textures.tones = Upload(textures, name + "_t", r.tones, e.bytes);
        e.textures.glow = Upload(textures, name + "_g", r.glow, e.bytes);
        e.textures.records = r.records;
        g_bytes += e.bytes;
        g_rasters[surface.get()] = {surface, std::chrono::steady_clock::now()};
        LogInfo("survival: finish {} made at {} in {:.0f} ms, {} MB held", key, r.raster->size, r.ms, g_bytes >> 20);
        e.task.reset();
        e.result.reset();
    }
    out = e.textures;
    Tidy(textures);
    return true;
}

void NoteFinishShown(TextureManager& textures, uint32_t material_index, const FinishSurface* surface, int skin_id) {
    const std::string key = surface && skin_id > 0 ? KeyOf(*surface, skin_id) : std::string();
    std::string& now = g_shown[material_index];
    if (now != key) {
        if (auto it = g_made.find(now); it != g_made.end()) it->second.shown = std::max(0, it->second.shown - 1);
        if (auto it = g_made.find(key); it != g_made.end()) ++it->second.shown;
        now = key;
    }
    Tidy(textures);
}

FinishGlow SkinGlow(int skin_id) {
    switch (skin_id) {
    case 24: return {{0.16f, 1.00f, 0.38f}, {0.10f, 0.70f, 0.26f}, 3, 0.35f};
    case 48: return {{1.00f, 0.50f, 0.14f}, {0.90f, 0.32f, 0.06f}, 3, 0.40f};
    case 54: return {{1.00f, 0.09f, 0.06f}, {1.00f, 0.30f, 0.22f}, 2, 1.80f};
    case 55: return {{1.00f, 0.56f, 0.14f}, {1.00f, 0.86f, 0.56f}, 3, 1.00f};
    case 56: return {{0.90f, 0.02f, 0.05f}, {1.00f, 0.16f, 0.12f}, 1, 1.00f};
    case 57: return {{0.10f, 0.62f, 1.00f}, {0.72f, 0.12f, 1.00f}, 0, 0.90f};
    case 58: return {{1.00f, 0.16f, 0.01f}, {1.00f, 0.52f, 0.08f}, 0, 1.10f};
    case 59: return {{0.30f, 0.70f, 1.00f}, {1.00f, 0.22f, 0.70f}, 0, 0.80f};
    case 60: return {{0.22f, 1.00f, 0.08f}, {0.50f, 1.00f, 0.16f}, 0, 0.80f};
    case 61: return {{1.00f, 0.70f, 0.22f}, {1.00f, 0.90f, 0.62f}, 0, 0.80f};
    case 62: return {{0.80f, 0.03f, 0.03f}, {1.00f, 0.20f, 0.10f}, 0, 0.80f};
    case 63: return {{1.00f, 0.62f, 0.26f}, {1.00f, 0.84f, 0.56f}, 0, 0.45f};
    default: return {};
    }
}

glm::vec3 SkinLightColour(int skin_id, float time) {
    const FinishGlow glow = SkinGlow(skin_id);
    if (glow.strength <= 0.0f) return {0.95f, 0.18f, 0.14f};
    return glm::mix(glow.a, glow.b, 0.5f + 0.5f * std::sin(time * 1.9f));
}

std::vector<uint8_t> FinishSwatch(int skin_id) {
    constexpr float kTexel = 0.30f;
    constexpr float kLength = kTexel * static_cast<float>(kSwatchWidth), kHeight = kTexel * static_cast<float>(kSwatchHeight);
    constexpr float kSlide = 0.66f * kHeight;
    std::vector<FinishSample> samples(static_cast<size_t>(kSwatchWidth) * kSwatchHeight);
    std::vector<uint8_t> out(samples.size() * 4);
    const auto bevel = [&](float down) { return down < kSlide ? std::min(down, kSlide - down) : down - kSlide; };
    ParallelChunks(kSwatchHeight, 8, [&](size_t, size_t begin, size_t end) {
        for (size_t y = begin; y < end; ++y) {
            for (size_t x = 0; x < kSwatchWidth; ++x) {
                const float along = (static_cast<float>(x) + 0.5f) * kTexel, down = (static_cast<float>(y) + 0.5f) * kTexel;
                const bool slide = down < kSlide;
                FinishTexel t;
                t.p = {-11.0f, slide ? 52.0f - down : 26.0f - down, along + 20.0f};
                t.n = {-1.0f, 0.0f, 0.0f};
                t.q = {t.p.z, t.p.y};
                t.zone = slide ? FinishZone::Slide : FinishZone::Grip;
                t.panel = {{20.0f + 0.3f * kLength, 52.0f - 0.5f * kSlide}, {0.5f * kLength, 0.5f * kSlide}};
                t.along = 0.25f + 0.6f * along / kLength;
                t.edge = std::min(8.0f, bevel(down));
                t.side = 1.0f;
                samples[y * kSwatchWidth + x] = EvalFinish(skin_id, t);
            }
        }
    });
    const FinishGlow glow = SkinGlow(skin_id);
    const glm::vec3 to_light = glm::normalize(glm::vec3(-0.35f, 0.62f, 0.70f)), half = glm::normalize(to_light + glm::vec3(0.0f, 0.0f, 1.0f));
    for (int y = 0; y < static_cast<int>(kSwatchHeight); ++y) {
        for (int x = 0; x < static_cast<int>(kSwatchWidth); ++x) {
            const auto at = [&](int i, int j) -> const FinishSample& {
                return samples[static_cast<size_t>(std::clamp(j, 0, static_cast<int>(kSwatchHeight) - 1)) * kSwatchWidth +
                               static_cast<size_t>(std::clamp(i, 0, static_cast<int>(kSwatchWidth) - 1))];
            };
            const FinishSample& s = at(x, y);
            const float down = (static_cast<float>(y) + 0.5f) * kTexel;
            const float round = down < kSlide ? 1.0f - 2.0f * down / kSlide : 0.8f - 1.6f * (down - kSlide) / (kHeight - kSlide);
            float tilt = 0.30f * round;
            if (bevel(down) < 0.8f) tilt += down < 0.5f * kSlide || down > kSlide ? 0.7f : -0.7f;
            const float dx = (at(x + 1, y).height - at(x - 1, y).height) / (2.0f * kTexel), dy = (at(x, y + 1).height - at(x, y - 1).height) / (2.0f * kTexel);
            const glm::vec3 n = glm::normalize(glm::vec3(-dx * 1.6f, tilt + dy * 1.6f, 1.0f));
            const glm::vec3 base = glm::pow(s.colour, glm::vec3(2.2f));
            const float gloss = 1.0f - s.roughness, power = 6.0f + 160.0f * gloss * gloss;
            const float spec = std::pow(std::max(0.0f, glm::dot(n, half)), power) * (0.15f + 1.6f * gloss) * s.specular;
            const glm::vec3 tone = kMaterialTones[static_cast<size_t>(s.tone)];
            const glm::vec3 lit = base * (0.42f + 1.25f * std::max(0.0f, glm::dot(n, to_light))) + tone * (spec + s.reflection * (0.35f + 0.65f * std::max(0.0f, n.y))) +
                                  glm::mix(glow.a, glow.b, s.phase) * (1.6f * s.glow * glow.strength);
            uint8_t* to = &out[(static_cast<size_t>(y) * kSwatchWidth + static_cast<size_t>(x)) * 4];
            for (int c = 0; c < 3; ++c) to[c] = static_cast<uint8_t>(std::pow(std::clamp(lit[c], 0.0f, 1.0f), 1.0f / 2.2f) * 255.0f + 0.5f);
            to[3] = 255;
        }
    }
    return out;
}

}
