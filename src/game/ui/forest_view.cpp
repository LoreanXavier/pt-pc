#include "game/ui/forest_view.h"

#include <stb_image.h>
#include <zlib.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <fstream>
#include <map>

#include "engine/core/log.h"
#include "engine/core/resource_path.h"
#include "engine/render/renderer.h"
#include "engine/render/texture_manager.h"

namespace pt::game {

namespace {

constexpr int kW = 1920;
constexpr int kH = 1080;
constexpr int kTrunkRows = 560;
constexpr int kGap = 2;
constexpr float kPi = 3.14159265f;
constexpr glm::vec3 kLuma(0.299f, 0.587f, 0.114f);

float Ramp(float a, float b, float v) {
    const float c = std::clamp((v - a) / (b - a), 0.0f, 1.0f);
    return c * c * (3.0f - 2.0f * c);
}

uint8_t Byte(float v) {
    return static_cast<uint8_t>(std::clamp(v * 255.0f + 0.5f, 0.0f, 255.0f));
}

std::vector<uint8_t> ReadFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

struct Pack {
    std::map<std::string, std::vector<uint8_t>, std::less<>> parts;

    bool Load(const std::filesystem::path& path) {
        const std::vector<uint8_t> file = ReadFile(path);
        if (file.size() < 12 || std::memcmp(file.data(), "PTFR", 4) != 0) return false;
        uint32_t version = 0, size = 0;
        std::memcpy(&version, file.data() + 4, 4);
        std::memcpy(&size, file.data() + 8, 4);
        if (version != 1 || size > 64u << 20) return false;
        std::vector<uint8_t> body(size);
        uLongf got = size;
        if (uncompress(body.data(), &got, file.data() + 12, static_cast<uLong>(file.size() - 12)) != Z_OK || got != size) return false;
        for (size_t at = 0; at + 20 <= body.size();) {
            char name[17] = {};
            std::memcpy(name, body.data() + at, 16);
            uint32_t bytes = 0;
            std::memcpy(&bytes, body.data() + at + 16, 4);
            at += 20;
            if (bytes > body.size() - at) return false;
            parts[name].assign(body.begin() + static_cast<ptrdiff_t>(at), body.begin() + static_cast<ptrdiff_t>(at + bytes));
            at += bytes;
        }
        return true;
    }
    template <class T>
    std::vector<T> Array(std::string_view name) const {
        const auto it = parts.find(name);
        if (it == parts.end()) return {};
        std::vector<T> out(it->second.size() / sizeof(T));
        std::memcpy(out.data(), it->second.data(), out.size() * sizeof(T));
        return out;
    }
};

struct Plane {
    int w = 0, h = 0, c = 1;
    std::vector<float> v;

    Plane() = default;
    Plane(int width, int height, int channels) : w(width), h(height), c(channels), v(size_t(width) * height * channels) {}
    float* Row(int y) { return v.data() + size_t(y) * w * c; }
    const float* Row(int y) const { return v.data() + size_t(y) * w * c; }
    float* At(int x, int y) { return Row(y) + size_t(x) * c; }
    const float* At(int x, int y) const { return Row(y) + size_t(x) * c; }
    Plane Cut(int x0, int y0, int x1, int y1) const {
        Plane out(x1 - x0, y1 - y0, c);
        for (int y = y0; y < y1; ++y) std::copy_n(At(x0, y), size_t(out.w) * c, out.Row(y - y0));
        return out;
    }
};

int Reflect(int i, int n) {
    while (i < 0 || i >= n) i = i < 0 ? -i : 2 * n - 2 - i;
    return i;
}

Plane Blur(const Plane& in, float sigma) {
    const int radius = (static_cast<int>(std::lround(sigma * 8.0f + 1.0f)) | 1) / 2;
    std::vector<float> k(static_cast<size_t>(radius) + 1);
    float sum = 0.0f;
    for (int i = 0; i <= radius; ++i) {
        k[i] = std::exp(-0.5f * static_cast<float>(i * i) / (sigma * sigma));
        sum += i ? 2.0f * k[i] : k[i];
    }
    for (float& f : k) f /= sum;
    const int c = in.c;
    const size_t row = size_t(in.w) * c;
    Plane across(in.w, in.h, c), out(in.w, in.h, c);
    std::vector<float> line(row + size_t(2 * radius) * c);
    for (int y = 0; y < in.h; ++y) {
        const float* s = in.Row(y);
        std::copy_n(s, row, line.data() + size_t(radius) * c);
        for (int i = 1; i <= radius; ++i) {
            for (int q = 0; q < c; ++q) {
                line[size_t(radius - i) * c + q] = s[size_t(Reflect(-i, in.w)) * c + q];
                line[size_t(radius + in.w - 1 + i) * c + q] = s[size_t(Reflect(in.w - 1 + i, in.w)) * c + q];
            }
        }
        float* d = across.Row(y);
        const float* m = line.data() + size_t(radius) * c;
        for (size_t x = 0; x < row; ++x) d[x] = m[x] * k[0];
        for (int i = 1; i <= radius; ++i) {
            const float* a = m - size_t(i) * c;
            const float* b = m + size_t(i) * c;
            const float f = k[i];
            for (size_t x = 0; x < row; ++x) d[x] += (a[x] + b[x]) * f;
        }
    }
    for (int y = 0; y < in.h; ++y) {
        float* d = out.Row(y);
        const float* m = across.Row(y);
        for (size_t x = 0; x < row; ++x) d[x] = m[x] * k[0];
        for (int i = 1; i <= radius; ++i) {
            const float* a = across.Row(Reflect(y - i, in.h));
            const float* b = across.Row(Reflect(y + i, in.h));
            const float f = k[i];
            for (size_t x = 0; x < row; ++x) d[x] += (a[x] + b[x]) * f;
        }
    }
    return out;
}

Plane WideBlur(const Plane& in, float sigma) {
    const int w = (in.w + 3) / 4, h = (in.h + 3) / 4;
    Plane small(w, h, in.c);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float* d = small.At(x, y);
            for (int j = 0; j < 4; ++j)
                for (int i = 0; i < 4; ++i) {
                    const float* s = in.At(std::min(in.w - 1, x * 4 + i), std::min(in.h - 1, y * 4 + j));
                    for (int q = 0; q < in.c; ++q) d[q] += s[q] * 0.0625f;
                }
        }
    }
    small = Blur(small, sigma * 0.25f);
    Plane out(in.w, in.h, in.c);
    for (int y = 0; y < in.h; ++y) {
        const float fy = std::clamp((static_cast<float>(y) - 1.5f) * 0.25f, 0.0f, static_cast<float>(h - 1));
        const int y0 = static_cast<int>(fy), y1 = std::min(h - 1, y0 + 1);
        const float b = fy - static_cast<float>(y0);
        for (int x = 0; x < in.w; ++x) {
            const float fx = std::clamp((static_cast<float>(x) - 1.5f) * 0.25f, 0.0f, static_cast<float>(w - 1));
            const int x0 = static_cast<int>(fx), x1 = std::min(w - 1, x0 + 1);
            const float a = fx - static_cast<float>(x0);
            const float *p = small.At(x0, y0), *r = small.At(x1, y0), *s = small.At(x0, y1), *t = small.At(x1, y1);
            float* d = out.At(x, y);
            for (int q = 0; q < in.c; ++q) d[q] = (p[q] * (1 - a) + r[q] * a) * (1 - b) + (s[q] * (1 - a) + t[q] * a) * b;
        }
    }
    return out;
}

struct Bytes {
    int w = 0, h = 0, c = 1;
    std::vector<uint8_t> v;

    Bytes() = default;
    Bytes(int width, int height, int channels) : w(width), h(height), c(channels), v(size_t(width) * height * channels) {}
    uint8_t* Row(int y) { return v.data() + size_t(y) * w * c; }
    const uint8_t* Row(int y) const { return v.data() + size_t(y) * w * c; }
    uint8_t* At(int x, int y) { return Row(y) + size_t(x) * c; }
    const uint8_t* At(int x, int y) const { return Row(y) + size_t(x) * c; }
};

Bytes ToBytes(const Plane& in) {
    Bytes out(in.w, in.h, in.c);
    for (size_t i = 0; i < in.v.size(); ++i) out.v[i] = Byte(in.v[i]);
    return out;
}

std::vector<int> RoundBrush(int size) {
    const int r = size / 2;
    std::vector<int> out(static_cast<size_t>(size));
    for (int i = 0; i < size; ++i) {
        const float dy = static_cast<float>(i - r);
        out[i] = static_cast<int>(std::lround(static_cast<float>(r) * std::sqrt(std::max(0.0f, 1.0f - dy * dy / static_cast<float>(r * r)))));
    }
    return out;
}

template <bool kMin>
void Pick(uint8_t* d, const uint8_t* s, size_t n) {
    for (size_t i = 0; i < n; ++i) d[i] = kMin ? (s[i] < d[i] ? s[i] : d[i]) : (s[i] > d[i] ? s[i] : d[i]);
}

template <bool kMin>
Bytes Spread(const Bytes& in, const std::vector<int>& brush) {
    const int r = static_cast<int>(brush.size()) / 2;
    const int reach = *std::max_element(brush.begin(), brush.end());
    const size_t row = size_t(in.w) * in.c;
    const uint8_t outside = kMin ? 255 : 0;
    std::vector<uint8_t> wide(row * brush.size() * static_cast<size_t>(reach + 1));
    const auto slot = [&](int y, int dx) { return wide.data() + row * (static_cast<size_t>(y % static_cast<int>(brush.size())) * (reach + 1) + dx); };
    std::vector<uint8_t> line(row + size_t(2 * reach) * in.c, outside);
    const auto widen = [&](int y) {
        std::copy_n(in.Row(y), row, line.data() + size_t(reach) * in.c);
        std::copy_n(in.Row(y), row, slot(y, 0));
        for (int dx = 1; dx <= reach; ++dx) {
            uint8_t* d = slot(y, dx);
            std::copy_n(slot(y, dx - 1), row, d);
            Pick<kMin>(d, line.data() + size_t(reach - dx) * in.c, row);
            Pick<kMin>(d, line.data() + size_t(reach + dx) * in.c, row);
        }
    };
    Bytes out(in.w, in.h, in.c);
    for (int y = 0; y < std::min(r, in.h); ++y) widen(y);
    for (int y = 0; y < in.h; ++y) {
        if (y + r < in.h) widen(y + r);
        uint8_t* d = out.Row(y);
        std::fill_n(d, row, outside);
        for (int i = -r; i <= r; ++i)
            if (y + i >= 0 && y + i < in.h) Pick<kMin>(d, slot(y + i, brush[static_cast<size_t>(i + r)]), row);
    }
    return out;
}

Bytes Flat(const Bytes& in, int size) {
    return Spread<true>(in, std::vector<int>(static_cast<size_t>(size), size / 2));
}

float Bilinear(const float* v, int w, int h, int c, int q, float x, float y) {
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const float a = x - static_cast<float>(x0), b = y - static_cast<float>(y0);
    const auto at = [&](int i, int j) { return i < 0 || j < 0 || i >= w || j >= h ? 0.0f : v[(size_t(j) * w + i) * c + q]; };
    return (at(x0, y0) * (1 - a) + at(x0 + 1, y0) * a) * (1 - b) + (at(x0, y0 + 1) * (1 - a) + at(x0 + 1, y0 + 1) * a) * b;
}

struct Noise {
    std::mt19937 engine;
    explicit Noise(uint32_t seed) : engine(seed) {}
    float operator()() {
        float s = 0.0f;
        for (int i = 0; i < 4; ++i) s += static_cast<float>(engine() >> 8) * (1.0f / 16777216.0f);
        return (s - 2.0f) * 1.7320508f;
    }
};

}

struct ForestPack {
    int atlas_w = 0, atlas_h = 0, steps = 0, rate = 0, lively = 0, small = 0, leaves = 0, branches = 0, cells_x = 0, cells_y = 0;
    std::vector<uint8_t> mark, stamp, hole, hole_raw, used, trunk, cover;
    std::vector<uint16_t> label;
    std::vector<float> gust, turbulence, groups, twigs, leaf, piece, branch, sky, sun, sites, frames;
    std::vector<float> s_branch, s_small, s_group, s_bend, s_tip;
    std::array<std::vector<uint8_t>, 4> front;

    bool Load(const std::filesystem::path& dir) {
        Pack p;
        if (!p.Load(dir / "forest.bin")) return false;
        const std::vector<int> head = p.Array<int>("head");
        if (head.size() != 12 || head[0] != kW || head[1] != kH) return false;
        atlas_w = head[2];
        atlas_h = head[3];
        steps = head[4];
        rate = head[5];
        lively = head[6];
        small = head[7];
        leaves = head[8];
        branches = head[9];
        cells_x = head[10];
        cells_y = head[11];
        const auto take = [&](std::string_view name, auto& out, size_t count) {
            out = p.Array<typename std::decay_t<decltype(out)>::value_type>(name);
            return out.size() == count;
        };
        const size_t all = size_t(kW) * kH;
        const size_t grid = size_t(cells_x + 1) * (cells_y + 1);
        std::vector<int16_t> turb;
        bool ok = atlas_w > 0 && atlas_w <= 8192 && atlas_h > 0 && atlas_h <= 8192 && steps > 0 && rate > 0 && take("mark", mark, 32 * 18) &&
                  take("stamp", stamp, 72 * 56) && take("hole", hole, all) && take("holeraw", hole_raw, all) && take("used", used, all) &&
                  take("trunk", trunk, size_t(kW) * kTrunkRows) && take("label", label, all) && take("gust", gust, steps) &&
                  take("turb", turb, size_t(steps) * 24) && take("groups", groups, 6 * 3) && take("twigs", twigs, 4 * 7) &&
                  take("leaves", leaf, size_t(leaves) * 13) && take("small", piece, size_t(small) * 14) &&
                  take("branches", branch, size_t(branches) * 2) && take("s_branch", s_branch, size_t(branches) * 7) &&
                  take("s_small", s_small, size_t(small) * 7) && take("s_group", s_group, 6 * 7) && take("s_bend", s_bend, size_t(leaves) * 7) &&
                  take("s_tip", s_tip, size_t(leaves) * 7) && take("sky", sky, grid) && take("sun", sun, grid * 4) && take("sites", sites, 4 * 9);
        if (!ok) return false;
        cover = p.Array<uint8_t>("cover");
        for (int i = 0; i < 4; ++i) {
            const float* s = &sites[size_t(i) * 9];
            ok = ok && take(std::string("front") + static_cast<char>('A' + i), front[i], static_cast<size_t>((s[7] - s[5]) * (s[8] - s[6])) * 3);
        }
        turbulence.resize(turb.size());
        for (size_t i = 0; i < turb.size(); ++i) turbulence[i] = static_cast<float>(turb[i]) / 8000.0f;
        for (const uint16_t l : label) ok = ok && l <= small;
        Pack ghost;
        return ok && ghost.Load(dir / "ghost.bin") && (frames = ghost.Array<float>("frames")).size() == 4 * 9;
    }
};

struct ForestImages {
    struct Image {
        std::string name;
        int slot = 0;
        uint32_t w = 0, h = 0;
        std::vector<std::vector<uint8_t>> levels;
    };
    std::vector<Image> images;
    std::shared_ptr<ForestPack> pack;
    std::string error;
    double seconds = 0.0;

    void Add(std::string name, int slot, Bytes&& rgba, int levels) {
        Image i;
        i.name = std::move(name);
        i.slot = slot;
        i.w = static_cast<uint32_t>(rgba.w);
        i.h = static_cast<uint32_t>(rgba.h);
        i.levels.push_back(std::move(rgba.v));
        int w = rgba.w, h = rgba.h;
        for (int level = 1; level < levels; ++level) {
            const int nw = std::max(1, w / 2), nh = std::max(1, h / 2);
            std::vector<uint8_t> next(size_t(nw) * nh * 4);
            const std::vector<uint8_t>& s = i.levels.back();
            for (int y = 0; y < nh; ++y)
                for (int x = 0; x < nw; ++x)
                    for (int q = 0; q < 4; ++q) {
                        const auto at = [&](int a, int b) { return int(s[(size_t(std::min(h - 1, b)) * w + std::min(w - 1, a)) * 4 + q]); };
                        next[(size_t(y) * nw + x) * 4 + q] = static_cast<uint8_t>((at(2 * x, 2 * y) + at(2 * x + 1, 2 * y) + at(2 * x, 2 * y + 1) + at(2 * x + 1, 2 * y + 1) + 2) / 4);
                    }
            i.levels.push_back(std::move(next));
            w = nw;
            h = nh;
        }
        images.push_back(std::move(i));
    }
};

namespace {

struct LogoArea {
    static constexpr int x0 = 100, y0 = 500, x1 = 700, y1 = 1080;
    Bytes mask{x1 - x0, y1 - y0, 1};

    explicit LogoArea(const Plane& picture) {
        const int w = mask.w, h = mask.h;
        constexpr int kBoxes[2][5] = {{215, 605, 455, 985, 88}, {400, 935, 530, 1010, 60}};
        for (const auto& b : kBoxes)
            for (int y = b[1]; y < b[3]; ++y)
                for (int x = b[0]; x < b[2]; ++x) {
                    const float* p = picture.At(x, y);
                    const float low = std::min({p[0], p[1], p[2]}) * 255.0f, high = std::max({p[0], p[1], p[2]}) * 255.0f;
                    *mask.At(x - x0, y - y0) = low > static_cast<float>(b[4]) && high - low < 45.0f ? 255 : 0;
                }
        const std::vector<int> seven(7, 3);
        const Bytes closed = Spread<true>(Spread<false>(mask, seven), seven);
        Bytes keep(w, h, 1);
        std::vector<uint8_t> seen(closed.v.size());
        std::vector<int> todo, area;
        for (int start = 0; start < w * h; ++start) {
            if (!closed.v[start] || seen[start]) continue;
            area.clear();
            todo.assign(1, start);
            seen[start] = 1;
            while (!todo.empty()) {
                const int at = todo.back();
                todo.pop_back();
                area.push_back(at);
                const int ax = at % w, ay = at / w;
                for (int j = std::max(0, ay - 1); j <= std::min(h - 1, ay + 1); ++j)
                    for (int i = std::max(0, ax - 1); i <= std::min(w - 1, ax + 1); ++i)
                        if (const int n = j * w + i; closed.v[n] && !seen[n]) {
                            seen[n] = 1;
                            todo.push_back(n);
                        }
            }
            if (area.size() >= 60)
                for (const int at : area) keep.v[at] = 255;
        }
        mask = Spread<false>(keep, RoundBrush(11));
    }
};

float Luma(const float* p) { return p[0] * kLuma.x + p[1] * kLuma.y + p[2] * kLuma.z; }

Plane PlateWithoutLogo(const Plane& picture, const LogoArea& logo, const std::vector<uint8_t>& stamp) {
    constexpr int x0 = LogoArea::x0, y0 = LogoArea::y0, x1 = LogoArea::x1, y1 = LogoArea::y1;
    const int w = x1 - x0, h = y1 - y0;
    const Plane part = picture.Cut(x0, y0, x1, y1);
    Plane light(w, h, 1);
    for (size_t i = 0; i < light.v.size(); ++i) light.v[i] = Luma(&part.v[i * 3]);
    light = Blur(light, 1.0f);
    const Bytes beside = Spread<false>(logo.mask, std::vector<int>(5, 2));
    Plane dark(w, h, 4);
    for (size_t i = 0; i < light.v.size(); ++i) {
        const float k = beside.v[i] == 0 && light.v[i] < 62.0f / 255.0f ? 1.0f : 0.0f;
        for (int q = 0; q < 3; ++q) dark.v[i * 4 + q] = part.v[i * 3 + q] * k;
        dark.v[i * 4 + 3] = k;
    }
    Plane sum(w, h, 4);
    const auto add = [&](const Plane& p, float share) {
        for (size_t i = 0; i < sum.v.size(); ++i) sum.v[i] += p.v[i] * share;
    };
    add(Blur(dark, 6.0f), 1.0f);
    add(WideBlur(dark, 14.0f), 0.10f);
    add(WideBlur(dark, 32.0f), 0.01f);
    Plane cover(w, h, 1);
    for (size_t i = 0; i < cover.v.size(); ++i) cover.v[i] = static_cast<float>(logo.mask.v[i]) / 255.0f;
    cover = Blur(cover, 2.0f);
    const Plane soft = Blur(picture.Cut(435, 640, 535, 770), 4.0f);
    Plane out = picture;
    std::mt19937 dice(3);
    std::array<std::pair<int, int>, 24 * 32> from;
    for (auto& f : from) f = {static_cast<int>(dice() % 30), static_cast<int>(dice() % 60)};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float a = *cover.At(x, y);
            if (a <= 0.0f) continue;
            const auto [u, v] = from[size_t(y / 30) * 32 + x / 30];
            const int gx = 455 + u + x % 30, gy = 660 + v + y % 30;
            const float* s = sum.At(x, y);
            float* d = out.At(x + x0, y + y0);
            for (int q = 0; q < 3; ++q) {
                const float grain = std::clamp(picture.At(gx, gy)[q] - soft.At(gx - 435, gy - 640)[q], -22.0f / 255.0f, 22.0f / 255.0f);
                d[q] = std::clamp(d[q] * (1.0f - a) + a * (s[q] / std::max(s[3], 1e-6f) + grain), 0.0f, 1.0f);
            }
        }
    constexpr int sw = 72, sh = 56;
    std::vector<float> stamped(stamp.size());
    for (size_t i = 0; i < stamp.size(); ++i) stamped[i] = static_cast<float>(stamp[i]) / 255.0f;
    const Plane leaf = picture.Cut(128, 846, 200, 902);
    struct Copy {
        float degrees, sx, sy, x, y, gain;
    };
    for (const Copy& c : {Copy{-22.0f, 1.05f, 0.72f, 268.0f, 826.0f, 0.85f}, Copy{160.0f, 0.8f, 0.6f, 246.0f, 872.0f, 0.8f}}) {
        const float co = std::cos(c.degrees * kPi / 180.0f), si = std::sin(c.degrees * kPi / 180.0f);
        for (int y = static_cast<int>(c.y) - 50; y < static_cast<int>(c.y) + 50; ++y)
            for (int x = static_cast<int>(c.x) - 50; x < static_cast<int>(c.x) + 50; ++x) {
                const float dx = (static_cast<float>(x) - c.x) / c.sx, dy = (static_cast<float>(y) - c.y) / c.sy;
                const float u = co * dx - si * dy + sw * 0.5f, v = si * dx + co * dy + sh * 0.5f;
                const float k = Bilinear(stamped.data(), sw, sh, 1, 0, u, v);
                if (k <= 0.0f) continue;
                float* d = out.At(x, y);
                for (int q = 0; q < 3; ++q) d[q] = std::clamp(d[q] * (1.0f - k) + Bilinear(leaf.v.data(), sw, sh, 3, q, u, v) * c.gain * k, 0.0f, 1.0f);
            }
    }
    return out;
}

constexpr float kInk = 0.975f;

Plane PlateUnderLogo(const Plane& picture, const Plane& plate, const LogoArea& logo, Bytes& layer) {
    constexpr int x0 = LogoArea::x0, y0 = LogoArea::y0;
    const int w = logo.mask.w, h = logo.mask.h;
    const Plane part = picture.Cut(x0, y0, LogoArea::x1, LogoArea::y1);
    const Plane soft = Blur(part, 0.7f);
    const Bytes mask = Spread<false>(logo.mask, std::vector<int>(3, 1));
    Bytes core(w, h, 1);
    for (size_t i = 0; i < core.v.size(); ++i)
        core.v[i] = mask.v[i] && std::min({part.v[i * 3], part.v[i * 3 + 1], part.v[i * 3 + 2]}) > 0.80f ? 255 : 0;
    const Bytes beside = Spread<false>(core, std::vector<int>(7, 3));
    layer = Bytes(w, h, 4);
    Plane away(w, h, 1);
    for (int i = 0; i < w * h; ++i) {
        const float* s = &soft.v[size_t(i) * 3];
        const float low = std::min({s[0], s[1], s[2]}), high = std::max({s[0], s[1], s[2]});
        float a = 0.0f;
        if (mask.v[i]) {
            const float leafy = Ramp(0.16f, 0.30f, 1.0f - low / std::max(high, 0.05f)) * Ramp(0.18f, 0.30f, high);
            a = 1.0f;
            const float* under = plate.At(x0 + i % w, y0 + i / w);
            for (int q = 0; q < 3; ++q)
                a = std::min(a, std::clamp((part.v[size_t(i) * 3 + q] - under[q]) / std::max(kInk - under[q], 0.05f), 0.0f, 1.0f));
            a *= beside.v[i] ? 1.0f - 0.85f * leafy * (low < 0.62f ? 1.0f : 0.0f) : (1.0f - leafy) * Ramp(0.35f, 0.55f, low);
            if (a < 0.04f) a = 0.0f;
            if (!beside.v[i]) away.v[i] = 1.0f;
        }
        layer.v[size_t(i) * 4] = layer.v[size_t(i) * 4 + 1] = layer.v[size_t(i) * 4 + 2] = Byte(kInk);
        layer.v[size_t(i) * 4 + 3] = Byte(a);
    }
    away = Blur(away, 1.0f);
    Plane out = plate;
    for (int i = 0; i < w * h; ++i) {
        const float k = beside.v[i] ? 0.0f : away.v[i];
        float* d = out.At(x0 + i % w, y0 + i / w);
        for (int q = 0; q < 3; ++q) d[q] = d[q] * (1.0f - k) + part.v[size_t(i) * 3 + q] * k;
    }
    return out;
}

void FillBehind(Plane& fill, const Plane& plate, const Plane& fine, const ForestPack& pack, int x0, int y0, int x1, int y1) {
    const int w = x1 - x0, h = y1 - y0;
    Plane dark(w, h, 4), grain(w, h, 3), sum(w, h, 4);
    Noise noise(static_cast<uint32_t>(x0 + 2));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float k = pack.hole_raw[size_t(y + y0) * kW + x + x0] == 0 && *fine.At(x + x0, y + y0) < 0.24f ? 1.0f : 0.0f;
            const float* s = plate.At(x + x0, y + y0);
            float* d = dark.At(x, y);
            for (int q = 0; q < 3; ++q) {
                d[q] = s[q] * k;
                grain.At(x, y)[q] = noise();
            }
            d[3] = k;
        }
    const auto add = [&](const Plane& p, float share) {
        for (size_t i = 0; i < sum.v.size(); ++i) sum.v[i] += p.v[i] * share;
    };
    add(Blur(dark, 4.0f), 1.0f);
    add(WideBlur(dark, 10.0f), 0.03f);
    add(WideBlur(dark, 28.0f), 0.001f);
    grain = Blur(grain, 0.6f);
    float power = 0.0f;
    for (const float g : grain.v) power += g * g;
    const float scale = 0.030f / std::sqrt(std::max(power / static_cast<float>(grain.v.size()), 1e-9f));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (int q = 0; q < 3; ++q)
                fill.At(x + x0, y + y0)[q] = sum.At(x, y)[q] / std::max(sum.At(x, y)[3], 1e-7f) + grain.At(x, y)[q] * scale;
}

void CutForest(const Plane& plate, const ForestPack& pack, ForestImages& out, const std::string& name) {
    Plane light(kW, kH, 1);
    for (size_t i = 0; i < light.v.size(); ++i) light.v[i] = Luma(&plate.v[i * 3]);
    const Plane fine = Blur(light, 0.8f);
    Plane fill = plate;
    FillBehind(fill, plate, fine, pack, 0, 360, 660, kH);
    FillBehind(fill, plate, fine, pack, 1840, 440, kW, 580);
    const Bytes soft = ToBytes(Blur(plate, 0.8f));
    const Bytes opened = Spread<false>(Spread<true>(soft, RoundBrush(17)), RoundBrush(17));
    Bytes top(kW, 470, 3);
    std::copy_n(soft.v.data(), top.v.size(), top.v.data());
    const Bytes closed = Spread<true>(Spread<false>(top, RoundBrush(13)), RoundBrush(13));
    const Bytes floor = Flat(ToBytes(Blur(plate, 0.6f)), 7);
    const Plane sharp = Blur(plate, 0.5f);
    Bytes base(kW, kH, 4), atlas(pack.atlas_w, pack.atlas_h, 4);
    for (int i = 0; i < pack.small; ++i) {
        const float* s = &pack.piece[size_t(i) * 14];
        if (s[13] > 0.5f) continue;
        const int w = static_cast<int>(s[2] - s[0]) + 2 * kGap, h = static_cast<int>(s[3] - s[1]) + 2 * kGap;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) atlas.At(static_cast<int>(s[4]) - kGap + x, static_cast<int>(s[5]) - kGap + y)[3] = 255;
    }
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            const size_t i = size_t(y) * kW + x;
            const float a = static_cast<float>(pack.hole[i]) / 255.0f;
            const float* p = plate.At(x, y);
            const float* f = fill.At(x, y);
            uint8_t* d = base.At(x, y);
            d[3] = 255;
            glm::vec3 back;
            for (int q = 0; q < 3; ++q) back[q] = std::clamp(p[q] * (1.0f - a) + f[q] * a, 0.0f, 1.0f);
            const uint16_t label = pack.label[i];
            if (label == 0) {
                for (int q = 0; q < 3; ++q) d[q] = Byte(back[q]);
                continue;
            }
            const float* s = &pack.piece[size_t(label - 1) * 14];
            uint8_t* leaf = atlas.At(static_cast<int>(s[4] - s[0]) + x, static_cast<int>(s[5] - s[1]) + y);
            if (s[13] > 0.5f && y < closed.h) {
                glm::vec3 clear;
                for (int q = 0; q < 3; ++q) {
                    clear[q] = std::min(1.0f, back[q] + std::max(0.0f, static_cast<float>(closed.At(x, y)[q]) / 255.0f - sharp.At(x, y)[q]));
                    d[q] = Byte(clear[q]);
                }
                leaf[3] = Byte(1.0f - glm::dot(back, kLuma) / std::max(glm::dot(clear, kLuma), 1e-3f));
            } else {
                for (int q = 0; q < 3; ++q) {
                    const float up = std::max(0.0f, sharp.At(x, y)[q] - static_cast<float>(opened.At(x, y)[q]) / 255.0f);
                    d[q] = Byte(std::max(back[q] - up, static_cast<float>(floor.At(x, y)[q]) / 255.0f * 0.9f));
                    leaf[q] = Byte(std::max(0.0f, back[q] - static_cast<float>(d[q]) / 255.0f));
                }
                leaf[3] = 255;
            }
        }
    size_t cover = 0;
    const auto sprite = [&](const float* b) {
        const int x0 = static_cast<int>(b[0]), y0 = static_cast<int>(b[1]), x1 = static_cast<int>(b[2]), y1 = static_cast<int>(b[3]);
        for (int y = y0 - kGap; y < y1 + kGap; ++y)
            for (int x = x0 - kGap; x < x1 + kGap; ++x) {
                const int sx = std::clamp(x, 0, kW - 1), sy = std::clamp(y, 0, kH - 1);
                const float u = static_cast<float>(pack.used[size_t(sy) * kW + sx]) / 255.0f;
                uint8_t* d = atlas.At(static_cast<int>(b[4]) + x - x0, static_cast<int>(b[5]) + y - y0);
                for (int q = 0; q < 3; ++q) {
                    const float p = plate.At(sx, sy)[q];
                    d[q] = Byte(u > 0.9f ? p : (p - fill.At(sx, sy)[q] * (1.0f - u)) / std::max(u, 0.25f));
                }
                const bool inside = x >= x0 && x < x1 && y >= y0 && y < y1;
                const size_t at = cover + size_t(y - y0) * (x1 - x0) + (x - x0);
                d[3] = inside && at < pack.cover.size() ? pack.cover[at] : 0;
            }
        cover += size_t(x1 - x0) * (y1 - y0);
    };
    for (int i = 0; i < 4; ++i) sprite(&pack.twigs[size_t(i) * 7 + 1]);
    for (int i = 0; i < pack.leaves; ++i) sprite(&pack.leaf[size_t(i) * 13 + 1]);
    Bytes trunks(kW, kTrunkRows, 4);
    for (int i = 0; i < kW * kTrunkRows; ++i) {
        for (int q = 0; q < 3; ++q) trunks.v[size_t(i) * 4 + q] = Byte(plate.v[size_t(i) * 3 + q]);
        trunks.v[size_t(i) * 4 + 3] = pack.trunk[i];
    }
    out.Add(name + "_plate", 0, std::move(base), 3);
    out.Add(name + "_trunks", 1, std::move(trunks), 3);
    out.Add(name + "_leaves", 2, std::move(atlas), 2);
}

void CutPlaces(const Plane& plate, const ForestPack& pack, ForestImages& out) {
    for (int n = 0; n < 4; ++n) {
        const float* s = &pack.sites[size_t(n) * 9];
        const float foot = s[1], tall = s[2], cut = s[4];
        const int x0 = static_cast<int>(s[5]), y0 = static_cast<int>(s[6]), x1 = static_cast<int>(s[7]), y1 = static_cast<int>(s[8]);
        constexpr int kEdge = 40;
        const int ex0 = std::max(0, x0 - kEdge), ey0 = std::max(0, y0 - kEdge), ex1 = std::min(kW, x1 + kEdge), ey1 = std::min(kH, y1 + kEdge);
        const Plane part = plate.Cut(ex0, ey0, ex1, ey1);
        Plane light(part.w, part.h, 1);
        for (size_t i = 0; i < light.v.size(); ++i) light.v[i] = Luma(&part.v[i * 3]);
        const Plane sharp = Blur(light, 0.9f), softer = Blur(light, 1.4f), mean = Blur(light, 7.0f);
        Plane spread(part.w, part.h, 1);
        for (size_t i = 0; i < spread.v.size(); ++i) spread.v[i] = (sharp.v[i] - mean.v[i]) * (sharp.v[i] - mean.v[i]);
        spread = Blur(spread, 9.0f);
        const Plane glow = WideBlur(part, 9.0f);
        Bytes place(x1 - x0, y1 - y0, 4);
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                const int px = x - ex0, py = y - ey0;
                const float detail = (*sharp.At(px, py) - *mean.At(px, py)) / std::sqrt(std::max(*spread.At(px, py), 1e-5f));
                const float dark = 1.0f - Ramp(0.24f, 0.40f, *softer.At(px, py));
                const uint8_t* m = &pack.front[n][(size_t(y - y0) * (x1 - x0) + (x - x0)) * 3];
                float front = std::max(static_cast<float>(m[0]) / 255.0f, static_cast<float>(m[1]) / 255.0f * dark) +
                              static_cast<float>(m[2]) / 255.0f * Ramp(0.0f, 0.8f, detail);
                if (n == 3) front += 0.55f * Ramp(0.5f, 1.6f, detail) * Ramp(0.22f, 0.34f, *sharp.At(px, py));
                const float q = std::clamp((foot - static_cast<float>(y)) / tall, 0.0f, 1.0f);
                const float band = std::clamp((cut - q) / cut, 0.0f, 1.0f);
                const float grass = band > 0.0f ? Ramp(-0.1f, 0.9f, detail * 0.45f + band * 2.1f - 0.75f) : 0.0f;
                uint8_t* d = place.At(x - x0, y - y0);
                for (int c = 0; c < 3; ++c) d[c] = Byte(glow.At(px, py)[c]);
                d[3] = Byte((1.0f - std::min(front, 1.0f)) * (1.0f - grass));
            }
        out.Add(std::string("forest_place_") + static_cast<char>('a' + n), 4 + n, std::move(place), 1);
    }
}

bool DecodePicture(const std::filesystem::path& path, Bytes& out) {
    const std::vector<uint8_t> file = ReadFile(path);
    int w = 0, h = 0, channels = 0;
    stbi_uc* pixels = file.empty() ? nullptr : stbi_load_from_memory(file.data(), static_cast<int>(file.size()), &w, &h, &channels, 4);
    if (!pixels) return false;
    out = Bytes(w, h, 4);
    std::copy_n(pixels, out.v.size(), out.v.data());
    stbi_image_free(pixels);
    return true;
}

void MakeImages(ForestView::Scene scene, const std::filesystem::path& game_dir, const std::shared_ptr<const ForestPack>& have, const std::atomic<bool>& stop,
                ForestImages& out) {
    const std::filesystem::path dir = ExecutableDir() / "forest";
    if (!have) {
        out.pack = std::make_shared<ForestPack>();
        if (!out.pack->Load(dir)) {
            out.error = "its data (forest/forest.bin, forest/ghost.bin beside the game) is missing or damaged";
            return;
        }
    }
    const ForestPack& pack = have ? *have : *out.pack;
    Bytes picture;
    if (!DecodePicture(game_dir / "sce_sys" / "pic1.png", picture)) {
        out.error = "no title picture (sce_sys/pic1.png) in the game's folder";
        return;
    }
    if (picture.w != kW || picture.h != kH) {
        out.error = std::format("the title picture is {} x {}, not 1920 x 1080", picture.w, picture.h);
        return;
    }
    Plane photo(kW, kH, 3);
    for (size_t i = 0; i < size_t(kW) * kH; ++i)
        for (int q = 0; q < 3; ++q) photo.v[i * 3 + q] = static_cast<float>(picture.v[i * 4 + q]) / 255.0f;
    for (int y = 0; y < 18; ++y)
        for (int x = 0; x < 32; ++x) {
            float sum = 0.0f;
            for (int j = 0; j < 60; ++j)
                for (int i = 0; i < 60; ++i) sum += Luma(photo.At(x * 60 + i, y * 60 + j));
            if (std::abs(sum / 3600.0f * 255.0f - static_cast<float>(pack.mark[size_t(y) * 32 + x])) > 4.0f) {
                out.error = "the title picture is another one than the forest";
                return;
            }
        }
    if (stop) return;
    const LogoArea logo(photo);
    Plane plate = PlateWithoutLogo(photo, logo, pack.stamp);
    if (scene == ForestView::Scene::Title) {
        Bytes layer;
        plate = PlateUnderLogo(photo, plate, logo, layer);
        CutForest(plate, pack, out, "forest_title");
        out.Add("forest_title_logo", 3, std::move(layer), 3);
        return;
    }
    CutForest(plate, pack, out, "forest_menu");
    if (stop) return;
    CutPlaces(plate, pack, out);
    for (int n = 0; n < 4 && !stop; ++n) {
        Bytes frames;
        const std::string name = std::string("ghost_") + static_cast<char>('a' + n);
        if (!DecodePicture(dir / (name + ".png"), frames)) {
            out.error = "forest/" + name + ".png beside the game is missing or damaged";
            return;
        }
        out.Add("forest_" + name, 8 + n, std::move(frames), 1);
    }
}

}

void ForestView::Springs::Set(const std::vector<float>& rows) {
    const size_t n = rows.size() / 7;
    delay.resize(n);
    which.resize(n);
    offset.resize(n);
    for (auto* v : {&pull, &drag, &mix, &mean, &place, &speed, &before, &now}) v->assign(n, 0.0f);
    for (size_t i = 0; i < n; ++i) {
        const float* r = &rows[i * 7];
        delay[i] = static_cast<int>(r[0]);
        which[i] = std::clamp(static_cast<int>(r[1]), 0, 23);
        offset[i] = static_cast<int>(r[2]);
        pull[i] = r[3] * r[3];
        drag[i] = 2.0f * r[4] * r[3];
        mix[i] = r[5];
        mean[i] = r[6];
        place[i] = r[6];
    }
}

void ForestView::Springs::Step(const ForestPack& pack, int step) {
    const float dt = 1.0f / static_cast<float>(pack.rate);
    const int steps = pack.steps;
    before.swap(now);
    for (size_t i = 0; i < place.size(); ++i) {
        const float g = pack.gust[static_cast<size_t>(((step - delay[i]) % steps + steps) % steps)];
        const float t = pack.turbulence[size_t(which[i]) * steps + (step + offset[i]) % steps];
        const float force = g * (1.0f - mix[i]) + g * mix[i] * t;
        speed[i] += dt * (pull[i] * (force - place[i]) - drag[i] * speed[i]);
        place[i] += dt * speed[i];
        now[i] = place[i] - mean[i];
    }
}

ForestView::ForestView() : dice_(std::random_device{}()) {}

ForestView::~ForestView() {
    stop_ = true;
    if (worker_.joinable()) worker_.join();
}

void ForestView::Init(Renderer& renderer, TextureManager& textures) {
    renderer_ = &renderer;
    textures_ = &textures;
}

void ForestView::Load(Scene scene) {
    if (!textures_ || (scene_ == scene && (ready_ || Loading()))) return;
    Release();
    scene_ = scene;
    failed_ = false;
    done_ = false;
    stop_ = false;
    images_ = std::make_unique<ForestImages>();
    worker_ = std::thread([this, scene, images = images_.get(), pack = pack_, dir = game_dir_] {
        const auto start = std::chrono::steady_clock::now();
        try {
            MakeImages(scene, dir, pack, stop_, *images);
        } catch (const std::exception& e) {
            images->error = e.what();
        }
        images->seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        done_ = true;
    });
}

void ForestView::Release() {
    stop_ = true;
    if (worker_.joinable()) worker_.join();
    images_.reset();
    ready_ = false;
    ghost_ = false;
    uploaded_ = 0;
    if (!made_.empty()) {
        renderer_->Gpu().WaitIdle();
        for (const uint32_t t : made_) textures_->ReleaseModelRef(t);
        made_.clear();
    }
    std::fill(std::begin(texture_), std::end(texture_), TextureManager::kWhite);
}

uint32_t ForestView::Upload(const std::string& name, const ForestImages& images, int which) {
    const ForestImages::Image& i = images.images[static_cast<size_t>(which)];
    std::vector<TextureMip> mips;
    for (size_t level = 0; level < i.levels.size(); ++level)
        mips.push_back({std::max(1u, i.w >> level), std::max(1u, i.h >> level), i.levels[level]});
    const TextureManager::ModelScope scope(*textures_);
    const uint32_t index = textures_->Create(name, gpu::Format::R8G8B8A8Unorm, mips);
    if (index == TextureManager::kWhite) return index;
    textures_->AddModelRef(index);
    made_.push_back(index);
    return index;
}

void ForestView::Update(float dt) {
    if (images_ && done_) {
        if (worker_.joinable()) worker_.join();
        if (images_->error.empty() && uploaded_ < images_->images.size()) {
            const ForestImages::Image& image = images_->images[uploaded_];
            const uint32_t t = Upload(image.name, *images_, static_cast<int>(uploaded_));
            texture_[image.slot] = t | ui::kUiClampU | ui::kUiClampV;
            if (t == TextureManager::kWhite) images_->error = "no video memory for it";
            images_->images[uploaded_].levels.clear();
            ++uploaded_;
        }
        if (!images_->error.empty()) {
            LogInfo("forest: off, {}", images_->error);
            Release();
            failed_ = true;
        } else if (uploaded_ >= images_->images.size()) {
            if (images_->pack) pack_ = images_->pack;
            LogInfo("forest: the {} is ready, {} leaves cut in {:.2f} s", scene_ == Scene::Title ? "title picture" : "menu's", pack_->small + pack_->leaves,
                    images_->seconds);
            images_.reset();
            branch_.Set(pack_->s_branch);
            small_.Set(pack_->s_small);
            group_.Set(pack_->s_group);
            bend_.Set(pack_->s_bend);
            tip_.Set(pack_->s_tip);
            step_ = scene_ == Scene::Title ? pack_->lively : static_cast<int>(dice_() % static_cast<uint32_t>(pack_->steps));
            rest_ = time_ = wind_ = 0.0f;
            ready_ = true;
        }
    }
    if (!ready_) return;
    dt = std::min(dt, 0.1f);
    if (hold_ >= 0.0f) {
        if (time_ != hold_) {
            const int lead = static_cast<int>(static_cast<float>(pack_->steps) * 0.35f);
            const int target = static_cast<int>(std::lround(hold_ * static_cast<float>(pack_->rate)));
            for (Springs* s : {&branch_, &small_, &group_, &bend_, &tip_}) {
                std::fill(s->place.begin(), s->place.end(), 0.0f);
                std::fill(s->speed.begin(), s->speed.end(), 0.0f);
            }
            for (step_ = target - lead - pack_->steps; step_ <= target;) Step();
            Step();
            time_ = hold_;
            ghost_time_ = hold_;
        }
        wind_ = 1.0f;
        rest_ = 0.0f;
        return;
    }
    time_ += dt;
    if (ghost_) {
        ghost_time_ += dt;
        if (ghost_time_ >= kRound) {
            ghost_time_ -= kRound;
            PlanVisits();
        }
    }
    wind_ = std::min(1.0f, wind_ + dt / 1.5f);
    rest_ += dt * static_cast<float>(pack_->rate);
    for (; rest_ >= 1.0f; rest_ -= 1.0f) Step();
}

void ForestView::Step() {
    const int step = (step_ % pack_->steps + pack_->steps) % pack_->steps;
    for (Springs* s : {&branch_, &small_, &group_, &bend_, &tip_}) s->Step(*pack_, step);
    ++step_;
}

void ForestView::Shown(const Springs& s, float between, std::vector<float>& out) const {
    const float w = Ramp(0.0f, 1.0f, wind_);
    out.resize(s.now.size());
    for (size_t i = 0; i < out.size(); ++i) out[i] = (s.before[i] + (s.now[i] - s.before[i]) * between) * w;
}

struct ForestView::Light {
    int nx = 0, ny = 0;
    std::vector<glm::vec4> v;

    glm::vec4 At(float x, float y) const {
        const float fx = std::clamp(x / kW * static_cast<float>(nx), 0.0f, static_cast<float>(nx) - 0.001f);
        const float fy = std::clamp(y / kH * static_cast<float>(ny), 0.0f, static_cast<float>(ny) - 0.001f);
        const int x0 = static_cast<int>(fx), y0 = static_cast<int>(fy);
        const float a = fx - static_cast<float>(x0), b = fy - static_cast<float>(y0);
        const glm::vec4* r = &v[size_t(y0) * (nx + 1) + x0];
        const glm::vec4* s = r + nx + 1;
        return (r[0] * (1 - a) + r[1] * a) * (1 - b) + (s[0] * (1 - a) + s[1] * a) * b;
    }
};

namespace {

glm::vec2 Turn(glm::vec2 p, float c, float s) { return {c * p.x - s * p.y, s * p.x + c * p.y}; }

void Triangles(std::vector<ui::UiVertex>& out, const ui::UiVertex& a, const ui::UiVertex& b, const ui::UiVertex& c, const ui::UiVertex& d) {
    out.push_back(a);
    out.push_back(b);
    out.push_back(c);
    out.push_back(a);
    out.push_back(c);
    out.push_back(d);
}

}

void ForestView::DrawForest(ui::UiBatch& batch, glm::vec2 origin, float scale, const Light& light, float alpha, float grain) {
    const ForestPack& p = *pack_;
    Shown(branch_, rest_, v_branch_);
    Shown(small_, rest_, v_small_);
    Shown(group_, rest_, v_group_);
    Shown(bend_, rest_, v_bend_);
    Shown(tip_, rest_, v_tip_);
    grid_.clear();
    for (int y = 0; y < light.ny; ++y)
        for (int x = 0; x < light.nx; ++x) {
            const auto corner = [&](int i, int j) {
                const glm::vec2 uv(static_cast<float>(i) / static_cast<float>(light.nx), static_cast<float>(j) / static_cast<float>(light.ny));
                return ui::UiVertex{origin + uv * glm::vec2(kW, kH) * scale, uv, light.v[size_t(j) * (light.nx + 1) + i]};
            };
            Triangles(grid_, corner(x, y), corner(x + 1, y), corner(x + 1, y + 1), corner(x, y + 1));
        }
    ui::UiDrawParams plate = ui::UiDrawParams::Plain(texture_[0]);
    plate.extra = glm::vec4(grain, std::floor(time_ * 24.0f), 1.0f / scale, alpha);
    plate.extra2 = glm::vec4(origin, 0.0f, 0.0f);
    batch.Draw(grid_, plate, ui::UiShade::Forest, ui::UiBlend::Alpha);
    const glm::vec2 atlas(static_cast<float>(p.atlas_w), static_cast<float>(p.atlas_h));
    const glm::vec2 window(static_cast<float>(batch.Extent().width), static_cast<float>(batch.Extent().height));
    add_.clear();
    over_.clear();
    for (int i = 0; i < p.small; ++i) {
        const float* s = &p.piece[size_t(i) * 14];
        const glm::vec2 lo = origin + glm::vec2(s[0] - 8.0f, s[1] - 8.0f) * scale, hi = origin + glm::vec2(s[2] + 8.0f, s[3] + 8.0f) * scale;
        if (hi.x < 0.0f || hi.y < 0.0f || lo.x > window.x || lo.y > window.y) continue;
        const glm::vec2 stem(s[6], s[7]);
        const size_t b = static_cast<size_t>(s[8]);
        const bool grass = s[12] > 0.5f, dark = s[13] > 0.5f;
        const float v = v_small_[i];
        const float a = s[9] * std::clamp(v, -1.6f, 1.6f);
        const float c = std::cos(a), sn = std::sin(a);
        const float across = p.branch[b * 2] * v_branch_[b];
        const glm::vec2 carried(across, across * p.branch[b * 2 + 1]);
        const float gain = (1.0f + s[10] * std::clamp(v, -1.5f, 1.8f)) * (1.0f + (s[11] - 1.0f) * wind_);
        const glm::vec4 l = light.At((s[0] + s[2]) * 0.5f, (s[1] + s[3]) * 0.5f);
        const glm::vec4 color = dark ? glm::vec4(0.0f, 0.0f, 0.0f, alpha * std::min(gain, 1.0f)) : glm::vec4(glm::vec3(l) * gain, alpha);
        const auto corner = [&](float x, float y) {
            const glm::vec2 q(x - stem.x, y - stem.y);
            const glm::vec2 at = grass ? glm::vec2(x - q.y * sn, y - q.y * (1.0f - c)) : Turn(q, c, sn) + stem + carried;
            return ui::UiVertex{origin + at * scale, glm::vec2(s[4] + x - s[0], s[5] + y - s[1]) / atlas, color};
        };
        Triangles(dark ? over_ : add_, corner(s[0] - 1.0f, s[1] - 1.0f), corner(s[2] + 1.0f, s[1] - 1.0f), corner(s[2] + 1.0f, s[3] + 1.0f),
                  corner(s[0] - 1.0f, s[3] + 1.0f));
    }
    const ui::UiDrawParams leaves = ui::UiDrawParams::Plain(texture_[2]);
    batch.Draw(add_, leaves, ui::UiShade::Material, ui::UiBlend::Additive);
    batch.Draw(over_, leaves, ui::UiShade::Material, ui::UiBlend::Alpha);
    grid_.clear();
    constexpr int kRows = 8;
    for (int y = 0; y < kRows; ++y)
        for (int x = 0; x < light.nx; ++x) {
            const auto corner = [&](int i, int j) {
                const glm::vec2 uv(static_cast<float>(i) / static_cast<float>(light.nx), static_cast<float>(j) / kRows);
                const glm::vec2 at = uv * glm::vec2(kW, kTrunkRows);
                return ui::UiVertex{origin + at * scale, uv, light.At(at.x, at.y)};
            };
            Triangles(grid_, corner(x, y), corner(x + 1, y), corner(x + 1, y + 1), corner(x, y + 1));
        }
    ui::UiDrawParams trunks = plate;
    trunks.textures[0] = texture_[1];
    batch.Draw(grid_, trunks, ui::UiShade::Forest, ui::UiBlend::Alpha);
    over_.clear();
    const auto swing = [&](int group) { return p.groups[size_t(group) * 3 + 2] * v_group_[static_cast<size_t>(group)]; };
    for (int i = 0; i < 4; ++i) {
        const float* t = &p.twigs[size_t(i) * 7];
        const int group = static_cast<int>(t[0]);
        const glm::vec2 foot(p.groups[size_t(group) * 3], p.groups[size_t(group) * 3 + 1]);
        const float turn = swing(group), c = std::cos(turn), sn = std::sin(turn);
        const auto corner = [&](float x, float y) {
            const glm::vec2 at = Turn(glm::vec2(x, y) - foot, c, sn) + foot;
            return ui::UiVertex{origin + at * scale, glm::vec2(t[5] + x - t[1], t[6] + y - t[2]) / atlas, glm::vec4(glm::vec3(light.At(x, y)), alpha)};
        };
        constexpr int kParts = 4;
        for (int y = 0; y < kParts; ++y)
            for (int x = 0; x < kParts; ++x) {
                const auto at = [&](int a, int b) {
                    return corner(t[1] + (t[3] - t[1]) * static_cast<float>(a) / kParts, t[2] + (t[4] - t[2]) * static_cast<float>(b) / kParts);
                };
                Triangles(over_, at(x, y), at(x + 1, y), at(x + 1, y + 1), at(x, y + 1));
            }
    }
    for (int i = 0; i < p.leaves; ++i) {
        const float* t = &p.leaf[size_t(i) * 13];
        const int group = static_cast<int>(t[0]);
        const glm::vec2 foot(p.groups[size_t(group) * 3], p.groups[size_t(group) * 3 + 1]);
        const float turn = swing(group), gc = std::cos(turn), gs = std::sin(turn);
        const glm::vec2 stem(t[7], t[8]), along(t[10], t[11]);
        const float length = std::max(t[9], 1.0f), bend = t[12] * v_bend_[static_cast<size_t>(i)];
        const float tip = std::clamp(0.20f * v_tip_[static_cast<size_t>(i)], -0.36f, 0.18f);
        const float gain = 1.0f - 0.45f * tip;
        const auto corner = [&](float x, float y) {
            glm::vec2 q = glm::vec2(x, y) - stem;
            const float a = bend * (0.35f + 0.65f * std::clamp(glm::length(q) / length, 0.0f, 1.2f));
            q = Turn(q, std::cos(a), std::sin(a));
            const float u = glm::dot(q, along), v = (-q.x * along.y + q.y * along.x) * (1.0f + tip);
            q = glm::vec2(u * along.x - v * along.y, u * along.y + v * along.x);
            const glm::vec2 at = Turn(q + stem - foot, gc, gs) + foot;
            return ui::UiVertex{origin + at * scale, glm::vec2(t[5] + x - t[1], t[6] + y - t[2]) / atlas, glm::vec4(glm::vec3(light.At(x, y)) * gain, alpha)};
        };
        constexpr int kParts = 5;
        for (int y = 0; y < kParts; ++y)
            for (int x = 0; x < kParts; ++x) {
                const auto at = [&](int a, int b) {
                    return corner(t[1] - 1.0f + (t[3] - t[1] + 2.0f) * static_cast<float>(a) / kParts, t[2] - 1.0f + (t[4] - t[2] + 2.0f) * static_cast<float>(b) / kParts);
                };
                Triangles(over_, at(x, y), at(x + 1, y), at(x + 1, y + 1), at(x, y + 1));
            }
    }
    batch.Draw(over_, leaves, ui::UiShade::Material, ui::UiBlend::Alpha);
}

namespace {

glm::vec2 SunAt(const ForestPack& p, float seconds, float gust, size_t cell, float x, float y) {
    const auto turns = [&](float hertz) { return 2.0f * kPi * std::round(hertz * ForestView::kRound) / ForestView::kRound * seconds; };
    const size_t cells = size_t(p.cells_x + 1) * (p.cells_y + 1);
    float f = 0.0f;
    for (int i = 0; i < 4; ++i) f += p.sun[cells * i + cell] * std::sin(turns(0.04f + 0.03f * static_cast<float>(i)) + static_cast<float>(i) * 1.7f);
    const float gx = (x - 1030.0f) / 120.0f, gy = (y - 190.0f) / 95.0f;
    const float glow = std::exp(-(gx * gx + gy * gy)) * (0.02f * std::sin(turns(0.23f)) + 0.03f * (gust - 0.6f));
    return {std::clamp(f / 1.35f, -1.6f, 2.0f) * 0.040f, glow};
}

}

void ForestView::DrawTitle(ui::UiBatch& batch, const UiCanvas& canvas, float alpha) {
    if (!ready_) return;
    const ForestPack& p = *pack_;
    Light light;
    light.nx = p.cells_x;
    light.ny = p.cells_y;
    const float gust = p.gust[static_cast<size_t>((step_ % p.steps + p.steps) % p.steps)];
    const float seconds = static_cast<float>(step_) / static_cast<float>(p.rate);
    for (int y = 0; y <= light.ny; ++y)
        for (int x = 0; x <= light.nx; ++x) {
            const glm::vec2 sun = SunAt(p, seconds, gust, light.v.size(), static_cast<float>(x) * kW / static_cast<float>(light.nx),
                                        static_cast<float>(y) * kH / static_cast<float>(light.ny));
            light.v.push_back(glm::vec4(glm::vec3((1.0f + sun.x * wind_) * (1.0f + sun.y * wind_) * alpha), 0.0f));
        }
    const float scale = canvas.scale * UiCanvas::kWidth / kW;
    DrawForest(batch, canvas.origin, scale, light, 1.0f, 0.0f);
    const glm::vec2 lo = canvas.origin + glm::vec2(LogoArea::x0, LogoArea::y0) * scale, hi = canvas.origin + glm::vec2(LogoArea::x1, LogoArea::y1) * scale;
    batch.Quad(lo, hi, glm::vec2(0.0f), glm::vec2(1.0f), glm::vec4(glm::vec3(alpha), 1.0f), ui::UiDrawParams::Plain(texture_[3]), ui::UiShade::Material,
               ui::UiBlend::Alpha);
}

void ForestView::DrawMenu(ui::UiBatch& batch, const UiCanvas& canvas, float light_up, float alpha) {
    if (!ready_ || light_up <= 0.0f || alpha <= 0.0f) return;
    const ForestPack& p = *pack_;
    const glm::vec2 window(static_cast<float>(batch.Extent().width), static_cast<float>(batch.Extent().height));
    const float scale = std::max(window.x / kW, window.y / kH);
    const glm::vec2 origin = (window - glm::vec2(kW, kH) * scale) * 0.5f;
    struct Shade {
        glm::vec2 centre, half;
        float left;
        float soft;
    };
    static constexpr Shade kShades[] = {{{970.0f, 262.0f}, {120.0f, 50.0f}, 0.55f, 190.0f}, {{950.0f, 520.0f}, {110.0f, 30.0f}, 0.60f, 150.0f}};
    Light light;
    light.nx = p.cells_x;
    light.ny = p.cells_y;
    const float gust = p.gust[static_cast<size_t>((step_ % p.steps + p.steps) % p.steps)];
    const float seconds = static_cast<float>(step_) / static_cast<float>(p.rate);
    constexpr glm::vec3 kTint(0.86f, 0.98f, 1.05f);
    for (int y = 0; y <= light.ny; ++y)
        for (int x = 0; x <= light.nx; ++x) {
            const glm::vec2 at(static_cast<float>(x) * kW / static_cast<float>(light.nx), static_cast<float>(y) * kH / static_cast<float>(light.ny));
            const size_t cell = light.v.size();
            const glm::vec2 sun = SunAt(p, seconds, gust, cell, at.x, at.y);
            const glm::vec2 screen = origin + at * scale;
            const glm::vec2 from = (screen - window * 0.5f) / (window * glm::vec2(0.62f, 0.72f));
            float v = std::clamp(1.08f - 0.42f * glm::dot(from, from), 0.0f, 1.0f) * 0.92f * 0.72f;
            const glm::vec2 page = (screen - canvas.origin) / canvas.scale;
            float shade = 1.0f;
            for (const Shade& s : kShades) {
                const glm::vec2 off = glm::max(glm::abs(page - s.centre) - s.half, glm::vec2(0.0f));
                const float d = glm::length(off) / s.soft;
                shade *= 1.0f - (1.0f - s.left) * (1.0f - Ramp(0.0f, 1.0f, d));
            }
            v *= shade * light_up * (1.0f + sun.x * wind_) * (1.0f + sun.y * wind_);
            light.v.push_back(glm::vec4(kTint * v, p.sky[cell] * 0.05f));
        }
    DrawForest(batch, origin, scale, light, alpha, 0.016f * light_up);
    if (ghost_) DrawGhost(batch, origin, scale, light, alpha);
}

void ForestView::StartGhost(uint32_t seed) {
    dice_.seed(seed);
    ghost_ = true;
    ghost_time_ = 0.0f;
    PlanVisits();
}

int ForestView::TakeCall(float& pan) {
    constexpr float kAfter[4] = {-0.3f, -0.1f, 0.65f, -0.2f};
    if (!ready_ || !ghost_) return -1;
    for (Visit& visit : visits_) {
        if (visit.called || ghost_time_ < visit.at + kAfter[visit.place]) continue;
        visit.called = true;
        pan = (pack_->sites[size_t(visit.place) * 9] / static_cast<float>(kW) * 2.0f - 1.0f) * 0.6f;
        return visit.place;
    }
    return -1;
}

float ForestView::Gust() const {
    return ready_ ? pack_->gust[static_cast<size_t>((step_ % pack_->steps + pack_->steps) % pack_->steps)] * wind_ : 0.0f;
}

void ForestView::PlanVisits() {
    constexpr float kLength[4] = {2.73f, 3.67f, 1.27f, 0.6f};
    int order[3] = {0, 1, 2};
    for (int i = 2; i > 0; --i) std::swap(order[i], order[dice_() % static_cast<uint32_t>(i + 1)]);
    const auto some = [&](float least, float most) { return least + (most - least) * static_cast<float>(dice_() >> 8) / 16777216.0f; };
    visits_.clear();
    const float starts[3] = {some(4.6f, 5.3f), some(9.2f, 11.0f), some(15.0f, 17.0f)};
    for (int i = 0; i < 3; ++i) visits_.push_back({order[i], starts[i], kLength[order[i]]});
    visits_.push_back({3, some(21.8f, 23.2f), kLength[3]});
}

void ForestView::DrawGhost(ui::UiBatch& batch, glm::vec2 origin, float scale, const Light& light, float alpha) {
    const ForestPack& p = *pack_;
    for (const Visit& visit : visits_) {
        const float u = ghost_time_ - visit.at;
        if (u < 0.0f || u >= visit.length) continue;
        const int n = visit.place;
        const float* s = &p.sites[size_t(n) * 9];
        const float* f = &p.frames[size_t(n) * 9];
        const float x = s[0], foot = s[1], tall = s[2];
        const float left = visit.length - u;
        const auto sway = [&](float hertz, float phase) { return std::sin(2.0f * kPi * hertz * u + phase); };
        const auto hem = [](float q) { const float d = (q - 0.10f) / 0.20f; return std::exp(-d * d); };
        float opacity = 1.0f;
        constexpr float kFrame = 1.0f / 30.0f;
        std::function<float(float)> lead;
        if (n == 3) {
            static constexpr float kFlicker[] = {0.0f, 0.05f, 1.0f, 0.46f, 0.13f, 0.43f, 0.81f, 0.79f, 0.76f, 0.71f, 0.66f, 0.62f, 0.56f, 0.50f, 0.27f, 0.10f, 0.02f, 0.0f};
            opacity = kFlicker[std::min<size_t>(std::size(kFlicker) - 1, static_cast<size_t>(u * 30.0f + 0.01f))] * 0.48f;
            lead = [](float) { return 0.0f; };
        } else {
            if (n == 2) {
                const float m = Ramp(0.12f, 0.55f, u) - 0.55f * Ramp(0.85f, 1.25f, u), skirt = Ramp(0.22f, 0.70f, u) - 0.35f * Ramp(0.95f, 1.35f, u);
                lead = [=](float q) { return -tall * (0.024f * m * std::pow(q, 0.6f) + 0.030f * skirt * hem(q)) + tall * 0.004f * sway(2.1f, 0.0f) * q; };
            } else {
                lead = [=](float q) {
                    return tall * (0.007f * sway(0.73f, 0.0f) * q + 0.004f * sway(1.9f, 1.0f) * q + (0.021f * sway(0.42f, 0.6f) + 0.007f * sway(1.1f, 0.0f)) * hem(q));
                };
            }
            if (n == 0) {
                const auto swing = lead;
                lead = [=](float q) { return swing(q) + tall * (-0.032f + 0.065f * std::pow(1.0f - q, 1.5f)); };
                opacity = std::clamp(u / 0.25f, 0.0f, 1.0f) * std::clamp(left / 0.72f, 0.0f, 1.0f);
            } else if (n == 1) {
                if (left < kFrame) opacity = 0.74f;
            } else if (u < kFrame || left < kFrame) {
                opacity = 0.45f;
            }
        }
        if (opacity <= 0.0f) continue;
        const float rise = n == 3 ? 0.0f : tall * 0.004f * sway(0.9f, 0.0f), zoom = n == 3 ? 1.0f : 1.0f + 0.012f * u;
        const float rate = f[8] * (n == 3 ? 1.0f : n == 1 ? 1.3f : 1.5f);
        const float frame = std::min(u * rate, f[0] - 1.0f);
        const int k = static_cast<int>(frame), next = std::min(k + 1, static_cast<int>(f[0]) - 1);
        const int across = std::max(1, static_cast<int>(f[1])), down = (static_cast<int>(f[0]) + across - 1) / across;
        const glm::vec2 cell(f[2] + 2.0f, f[3] + 2.0f), sheet = cell * glm::vec2(static_cast<float>(across), static_cast<float>(down));
        const auto corner_of = [&](int i) { return (glm::vec2(static_cast<float>(i % across), static_cast<float>(i / across)) * cell + 1.0f) / sheet; };
        const glm::vec2 uv = corner_of(k), step = corner_of(next) - uv, size = glm::vec2(f[2], f[3]) / sheet;
        const glm::vec4 lit = light.At(x, foot - tall * 0.5f);
        strip_.clear();
        const glm::vec2 place(s[5], s[6]), place_size(s[7] - s[5], s[8] - s[6]);
        constexpr int kRows = 28;
        for (int r = 0; r < kRows; ++r) {
            const auto at = [&](float side, int row) {
                const float t = static_cast<float>(row) / kRows;
                const float up = (f[5] + f[7] * t) * zoom;
                const float q = std::clamp(-up / tall, 0.0f, 1.0f);
                const glm::vec2 point(x + (f[4] + f[6] * side) * zoom + lead(q), foot + up + rise * q);
                const glm::vec2 behind = (point + 0.0f - place) / place_size;
                return ui::UiVertex{origin + point * scale, uv + size * glm::vec2(side, t), glm::vec4(behind, lit.y / 0.98f, opacity * alpha)};
            };
            Triangles(strip_, at(0.0f, r), at(1.0f, r), at(1.0f, r + 1), at(0.0f, r + 1));
        }
        static constexpr float kBright[4] = {1.12f, 1.42f, 1.10f, 1.15f};
        static constexpr float kHair[4] = {0.45f, 0.66f, 0.66f, 0.66f};
        ui::UiDrawParams d = ui::UiDrawParams::Plain(texture_[8 + n]);
        d.textures[1] = texture_[4 + n];
        d.material[0] = glm::vec4(step, frame - static_cast<float>(k), s[3]);
        d.material[1] = glm::vec4((foot - s[6]) / tall, -(s[8] - s[6]) / tall, kBright[n], kHair[n]);
        d.extra = glm::vec4(0.030f, std::floor(time_ * 24.0f) + 7.0f, 1.0f / scale, 1.0f);
        d.extra2 = glm::vec4(origin, 0.0f, 0.0f);
        batch.Draw(strip_, d, ui::UiShade::ForestGhost, ui::UiBlend::Alpha);
    }
}

}
