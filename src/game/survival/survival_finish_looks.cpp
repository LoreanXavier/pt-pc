#include "game/survival/survival_finish_looks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <vector>

#include <glm/glm.hpp>

namespace pt::game {
namespace {

using glm::vec2;
using glm::vec3;
using Tone = MaterialTone;
using Zone = FinishZone;

constexpr float kTau = 6.28318530718f;

uint32_t Mix(uint32_t h) {
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    return h ^ (h >> 15);
}
float Rand(int x, int y, int z, uint32_t seed) {
    return static_cast<float>(Mix(static_cast<uint32_t>(x) * 0x9E3779B1u ^ static_cast<uint32_t>(y) * 0x85EBCA77u ^ static_cast<uint32_t>(z) * 0xC2B2AE3Du ^
                                  seed * 0x27D4EB2Fu) >>
                              8) /
           16777216.0f;
}
float Clamp01(float v) {
    return std::clamp(v, 0.0f, 1.0f);
}
float Step(float lo, float hi, float v) {
    const float t = Clamp01((v - lo) / (hi - lo));
    return t * t * (3.0f - 2.0f * t);
}
float Fract(float v) {
    return v - std::floor(v);
}

float Noise(const vec3& p, uint32_t seed) {
    const vec3 c = glm::floor(p);
    vec3 f = p - c;
    f = f * f * (3.0f - 2.0f * f);
    const int x = static_cast<int>(c.x), y = static_cast<int>(c.y), z = static_cast<int>(c.z);
    const auto row = [&](int dy, int dz) { return glm::mix(Rand(x, y + dy, z + dz, seed), Rand(x + 1, y + dy, z + dz, seed), f.x); };
    return glm::mix(glm::mix(row(0, 0), row(1, 0), f.y), glm::mix(row(0, 1), row(1, 1), f.y), f.z);
}
float Fbm(vec3 p, int octaves, uint32_t seed) {
    float sum = 0.0f, amp = 0.5f, total = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * Noise(p, seed + static_cast<uint32_t>(i));
        total += amp;
        p = vec3(p.y * 2.03f + 7.1f, p.z * 2.03f - 3.7f, p.x * 2.03f + 1.3f);
        amp *= 0.5f;
    }
    return sum / total;
}
float Fbm(const vec2& p, int octaves, uint32_t seed) {
    return Fbm(vec3(p, 0.37f), octaves, seed);
}

struct Cells {
    float near = 9.0f;
    float border = 9.0f;
    float id = 0.0f;
    vec2 offset{0.0f};
};
Cells Worley(const vec2& p, uint32_t seed, float jitter = 0.9f) {
    const int x = static_cast<int>(std::floor(p.x)), y = static_cast<int>(std::floor(p.y));
    Cells out;
    vec2 best(0.0f);
    std::array<vec2, 25> points;
    size_t n = 0;
    for (int j = -2; j <= 2; ++j) {
        for (int i = -2; i <= 2; ++i) {
            const vec2 c(static_cast<float>(x + i) + 0.5f + jitter * (Rand(x + i, y + j, 1, seed) - 0.5f),
                         static_cast<float>(y + j) + 0.5f + jitter * (Rand(x + i, y + j, 2, seed) - 0.5f));
            const vec2 d = p - c;
            const float r = glm::length(d);
            points[n++] = c;
            if (r < out.near) {
                out.near = r;
                out.id = Rand(x + i, y + j, 3, seed);
                out.offset = d;
                best = c;
            }
        }
    }
    for (const vec2& c : points) {
        const vec2 way = c - best;
        const float l = glm::length(way);
        if (l > 1.0e-4f) out.border = std::min(out.border, glm::dot(0.5f * (c + best) - p, way / l));
    }
    return out;
}

float Hex(const vec2& p, float& id) {
    const vec2 s(1.0f, 1.7320508f);
    const vec2 ca = glm::floor(p / s) + 0.5f, cb = glm::floor((p - s * 0.5f) / s) + 0.5f;
    const vec2 a = p - ca * s, b = p - s * 0.5f - cb * s;
    const bool first = glm::dot(a, a) < glm::dot(b, b);
    const vec2 h = glm::abs(first ? a : b);
    const vec2 c = first ? ca : cb;
    id = Rand(static_cast<int>(std::floor(c.x)), static_cast<int>(std::floor(c.y)), first ? 1 : 2, 77);
    return 0.5f - std::max(h.x, h.x * 0.5f + h.y * 0.8660254f);
}

float Segment(const vec2& p, const vec2& a, const vec2& b) {
    const vec2 ab = b - a, ap = p - a;
    const float t = Clamp01(glm::dot(ap, ab) / std::max(glm::dot(ab, ab), 1.0e-6f));
    return glm::length(ap - ab * t);
}

struct Glyph {
    char c;
    std::string_view strokes;
};
constexpr std::array<Glyph, 23> kGlyphs = {{
    {'0', "10304145361605010110"}, {'1', "152620 1030"}, {'2', "05163645440040"}, {'3', "051636454433 1333 334241301001"},
    {'4', "3630 360242"}, {'5', "460603334241301001"}, {'6', "45361605011030414233 3303"}, {'7', "064610"},
    {'8', "130405163645443313 1302011030414233"}, {'A', "000416364440 0242"}, {'C', "4536160501103041"}, {'D', "00063645413000"},
    {'E', "46060040 0333"}, {'G', "45361605011030414323"}, {'I', "2026"}, {'L', "060040"}, {'N', "00064046"},
    {'O', "10304145361605010110"}, {'P', "00063645443303"}, {'R', "00063645443303 2340"}, {'S', "453616050413334241301001"},
    {'T', "0646 2620"}, {'W', "0610233046"},
}};

float Text(vec2 p, std::string_view text, float height) {
    constexpr float kAdvance = 5.4f;
    const float unit = height / 6.0f;
    p /= unit;
    p.x += (kAdvance * static_cast<float>(text.size()) - 1.4f) * 0.5f;
    p.y += 3.0f;
    if (p.y < -3.0f || p.y > 9.0f || p.x < -2.0f) return 9.0f;
    const size_t at = static_cast<size_t>(std::max(0.0f, std::floor((p.x + 0.7f) / kAdvance)));
    if (at >= text.size()) return 9.0f;
    p.x -= kAdvance * static_cast<float>(at);
    float best = 99.0f;
    for (const Glyph& g : kGlyphs) {
        if (g.c != text[at]) continue;
        const auto point = [&](size_t k) { return vec2(static_cast<float>(g.strokes[k] - '0'), static_cast<float>(g.strokes[k + 1] - '0')); };
        for (size_t begin = 0; begin < g.strokes.size();) {
            const size_t end = std::min(g.strokes.find(' ', begin), g.strokes.size());
            for (size_t k = begin; k + 4 <= end; k += 2) best = std::min(best, Segment(p, point(k), point(k + 2)));
            begin = end + 1;
        }
    }
    return best * unit;
}

struct Ornament {
    static constexpr int kSize = 1024;
    std::vector<uint8_t> height;
    float mm = 1.0f;

    explicit Ornament(float across) : height(static_cast<size_t>(kSize) * kSize, 0), mm(across) {}

    float At(vec2 p) const {
        p = glm::fract(p / mm) * static_cast<float>(kSize) - 0.5f;
        const vec2 c = glm::floor(p), f = p - c;
        const auto h = [&](int i, int j) {
            const int x = (static_cast<int>(c.x) + i) & (kSize - 1), y = (static_cast<int>(c.y) + j) & (kSize - 1);
            return static_cast<float>(height[static_cast<size_t>(y) * kSize + static_cast<size_t>(x)]) / 255.0f;
        };
        return glm::mix(glm::mix(h(0, 0), h(1, 0), f.x), glm::mix(h(0, 1), h(1, 1), f.x), f.y);
    }
    void Dab(vec2 at, float radius) {
        const float px = static_cast<float>(kSize) / mm;
        at *= px;
        radius *= px;
        const int reach = static_cast<int>(std::ceil(radius)) + 1;
        const int cx = static_cast<int>(std::floor(at.x)), cy = static_cast<int>(std::floor(at.y));
        for (int j = -reach; j <= reach; ++j) {
            for (int i = -reach; i <= reach; ++i) {
                const float d = glm::length(vec2(static_cast<float>(cx + i), static_cast<float>(cy + j)) + 0.5f - at) / radius;
                if (d >= 1.0f) continue;
                uint8_t& to = height[static_cast<size_t>((cy + j) & (kSize - 1)) * kSize + static_cast<size_t>((cx + i) & (kSize - 1))];
                to = std::max(to, static_cast<uint8_t>(255.0f * std::min(1.0f, 1.25f * std::sqrt(1.0f - d * d))));
            }
        }
    }
    void Leaf(vec2 at, float heading, float length, float bend, float width) {
        const int steps = std::max(6, static_cast<int>(length / 0.05f));
        for (int i = 0; i <= steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            Dab(at, std::max(0.03f, width * std::sin(3.0f * std::pow(1.0f - t, 0.75f)) * (1.0f - 0.55f * t)));
            const float a = heading + bend * t;
            at += vec2(std::cos(a), std::sin(a)) * (length / static_cast<float>(steps));
        }
    }
    void Acanthus(vec2 at, float heading, float length, float hand) {
        Leaf(at, heading, length, hand * 1.5f, length * 0.150f);
        for (int i = 0; i < 3; ++i) {
            const float t = 0.10f + 0.20f * static_cast<float>(i), a = heading + hand * 1.5f * t;
            const vec2 from = at + vec2(std::cos(heading + hand * 0.75f * t), std::sin(heading + hand * 0.75f * t)) * (length * t);
            Leaf(from, a - hand * (0.95f - 0.18f * static_cast<float>(i)), length * (0.52f - 0.10f * static_cast<float>(i)), hand * 1.1f, length * 0.095f);
        }
    }
    void Scroll(vec2 centre, float radius, float start, float hand) {
        constexpr float kTurns = 1.30f;
        const float stem = 0.030f * radius + 0.10f;
        const int steps = static_cast<int>(radius * kTurns * kTau / 0.05f);
        float next = 0.45f;
        for (int i = 0; i <= steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps), turned = t * kTurns * kTau, a = start + hand * turned;
            const float r = radius * (1.0f - 0.66f * std::pow(t, 0.80f));
            const vec2 at = centre + r * vec2(std::cos(a), std::sin(a));
            Dab(at, stem * (1.25f - 0.55f * t));
            if (turned < next || t > 0.90f) continue;
            next += 0.62f;
            Leaf(at, a + hand * kTau * 0.25f + hand * 0.45f, r * 0.52f, hand * 1.5f, r * 0.085f);
        }
        const float eye = 0.27f * radius;
        for (int i = 0; i < 5; ++i) Leaf(centre, start + static_cast<float>(i) * kTau / 5.0f, eye, 0.7f, eye * 0.30f);
        Dab(centre, eye * 0.30f);
    }
};

const Ornament& Scrollwork() {
    static const Ornament tile = [] {
        Ornament o(44.0f);
        constexpr int kRows = 3, kRings = 4;
        const float across = o.mm / static_cast<float>(kRings), down = o.mm / static_cast<float>(kRows), r = across * 0.5f;
        for (int row = 0; row < kRows; ++row) {
            for (int i = 0; i < kRings; ++i) {
                const float up = i % 2 == 0 ? 1.0f : -1.0f;
                const vec2 c((static_cast<float>(i) + 0.33f * static_cast<float>(row)) * across, (static_cast<float>(row) + 0.5f) * down);
                for (int k = 0; k <= 400; ++k) {
                    const float a = kTau * 0.5f * (1.0f - static_cast<float>(k) / 400.0f);
                    o.Dab(c + r * vec2(std::cos(a), up * std::sin(a)), 0.34f);
                }
                o.Scroll(c, r * 0.98f, 0.0f, -up);
                for (int k = 0; k < 3; ++k) {
                    const float a = kTau * (0.40f - 0.125f * static_cast<float>(k));
                    const vec2 at = c + r * vec2(std::cos(a), up * std::sin(a));
                    o.Acanthus(at, up * (a - kTau * 0.25f + 0.75f), 4.1f - 0.5f * static_cast<float>(k), -up);
                }
                const vec2 fork = c + vec2(r, 0.0f);
                o.Acanthus(fork, -up * 1.15f, 4.6f, up);
                o.Acanthus(fork, -up * 1.95f, 3.4f, -up);
                o.Dab(fork, 0.62f);
            }
        }
        return o;
    }();
    return tile;
}

const Ornament& Damask() {
    static const Ornament tile = [] {
        Ornament o(22.0f);
        for (const vec2 at : {vec2(5.5f, 0.0f), vec2(16.5f, 11.0f)}) {
            for (const float side : {-1.0f, 1.0f}) {
                const auto turned = [&](float a) { return side > 0.0f ? a : kTau * 0.5f - a; };
                for (int i = 0; i <= 400; ++i) {
                    const float t = static_cast<float>(i) / 400.0f;
                    o.Dab(at + vec2(side * 5.5f * (0.5f - 0.5f * std::cos(t * kTau * 0.5f)), t * 11.0f), 0.16f);
                }
                for (int i = 0; i < 5; ++i) {
                    const float f = static_cast<float>(i);
                    o.Leaf(at + vec2(0.0f, 4.4f + 0.55f * f), turned(0.15f + 0.30f * f), 3.4f - 0.35f * f, side * 0.9f, 0.52f - 0.04f * f);
                }
                o.Leaf(at + vec2(0.0f, 4.2f), turned(-0.7f), 2.6f, side * 1.9f, 0.42f);
                o.Leaf(at + vec2(0.0f, 3.2f), turned(-0.5f), 1.7f, side * 1.6f, 0.30f);
                o.Scroll(at + vec2(side * 2.4f, 2.2f), 1.1f, turned(1.2f), side);
            }
            o.Leaf(at + vec2(0.0f, 7.0f), kTau * 0.25f, 3.0f, 0.0f, 0.62f);
            o.Dab(at + vec2(0.0f, 2.2f), 0.5f);
        }
        return o;
    }();
    return tile;
}

struct Mat {
    vec3 colour{0.2f};
    float specular = 0.6f;
    float roughness = 0.4f;
    float reflection = 0.1f;
    Tone tone = Tone::Steel;
};
Mat Paint(const vec3& colour, float roughness = 0.62f, float specular = 0.30f) {
    return {colour, specular, roughness, 0.03f, Tone::Clear};
}
Mat Gloss(const vec3& colour, float roughness = 0.16f) {
    return {colour, 0.95f, roughness, 0.13f, Tone::Clear};
}
Mat Stained(const vec3& colour, float roughness = 0.42f) {
    return {colour, 0.38f, roughness, 0.05f, Tone::Clear};
}

const Mat kSteel{{0.60f, 0.60f, 0.61f}, 0.90f, 0.28f, 0.25f, Tone::Steel};
const Mat kDarkSteel{{0.30f, 0.30f, 0.32f}, 0.75f, 0.36f, 0.16f, Tone::Steel};
const Mat kBlued{{0.120f, 0.150f, 0.235f}, 1.00f, 0.17f, 0.32f, Tone::Blued};
const Mat kFireBlue{{0.10f, 0.20f, 0.52f}, 1.00f, 0.15f, 0.34f, Tone::Blue};
const Mat kStraw{{0.66f, 0.47f, 0.20f}, 0.95f, 0.20f, 0.28f, Tone::Gold};
const Mat kNickel{{0.68f, 0.66f, 0.63f}, 0.95f, 0.17f, 0.36f, Tone::Nickel};
const Mat kChrome{{0.76f, 0.78f, 0.81f}, 1.00f, 0.08f, 0.55f, Tone::Steel};
const Mat kGold{{0.83f, 0.67f, 0.35f}, 1.00f, 0.16f, 0.42f, Tone::Gold};
const Mat kRose{{0.80f, 0.61f, 0.54f}, 1.00f, 0.17f, 0.40f, Tone::Rose};
const Mat kCopper{{0.72f, 0.45f, 0.32f}, 1.00f, 0.20f, 0.36f, Tone::Copper};
const Mat kBronze{{0.47f, 0.35f, 0.22f}, 0.90f, 0.27f, 0.25f, Tone::Bronze};
const Mat kBrass{{0.70f, 0.58f, 0.33f}, 0.95f, 0.22f, 0.30f, Tone::Brass};
const Mat kBlack{{0.125f, 0.125f, 0.135f}, 0.55f, 0.40f, 0.10f, Tone::Steel};
const Mat kBlackGloss{{0.070f, 0.070f, 0.080f}, 1.00f, 0.10f, 0.16f, Tone::Clear};
const Mat kIvory{{0.86f, 0.81f, 0.69f}, 0.80f, 0.26f, 0.06f, Tone::Clear};

struct Parts {
    Mat slide = kDarkSteel;
    Mat frame = kDarkSteel;
    Mat small = kBlack;
    Mat grip = Paint({0.16f, 0.16f, 0.17f});
    Mat barrel{vec3(-1.0f)};
    Mat bare = kSteel;
    float wear = 0.25f;
    float shade = 0.75f;
    float grain = 0.8f;
    float grime = 0.45f;
    bool wood = false;
};

struct Maker {
    const FinishTexel& t;
    FinishSample s;
    Parts parts;
    float ahead = 0.0f;

    explicit Maker(const FinishTexel& texel) : t(texel) {}

    bool Showpiece() const { return t.zone == Zone::Slide || t.zone == Zone::Cylinder; }
    bool Metal() const { return t.zone != Zone::Grip && t.zone != Zone::Forend; }
    bool Large() const { return Showpiece() || t.zone == Zone::Barrel || t.zone == Zone::Frame; }
    vec2 Reading() const { return {(t.p.x > 0.0f ? -1.0f : 1.0f) * (t.p.z - t.panel.centre.x - ahead), t.p.y - t.panel.centre.y}; }

    void Lay(const Mat& m, float k) {
        k = Clamp01(k);
        s.colour = glm::mix(s.colour, m.colour, k);
        s.specular = glm::mix(s.specular, m.specular, k);
        s.roughness = glm::mix(s.roughness, m.roughness, k);
        s.reflection = glm::mix(s.reflection, m.reflection, k);
        if (k > 0.5f) s.tone = m.tone;
    }
    void Base(const Parts& p) {
        parts = p;
        const Mat* m = &p.slide;
        switch (t.zone) {
        case Zone::Barrel: m = p.barrel.colour.x >= 0.0f ? &p.barrel : &p.slide; break;
        case Zone::Frame: m = &p.frame; break;
        case Zone::Small: m = &p.small; break;
        case Zone::Grip:
        case Zone::Forend: m = &p.grip; break;
        default: break;
        }
        Lay(*m, 1.0f);
        if (!Metal() && p.wood) {
            const vec3 g(t.p.x * 0.50f, t.p.y * 0.50f, t.p.z * 0.040f);
            const float figure = Fbm(g + vec3(0.0f, 0.0f, 2.0f * Noise(t.p * 0.03f, 21)), 4, 22);
            const float ring = 0.5f + 0.5f * std::sin(kTau * (figure * 3.2f + t.p.y * 0.05f));
            const float pore = Step(0.62f, 0.80f, Noise(vec3(t.p.x * 3.4f, t.p.y * 3.4f, t.p.z * 0.16f), 23));
            s.colour *= (0.78f + 0.34f * ring * (0.65f + 0.5f * figure)) * (1.0f - 0.24f * pore);
            s.roughness += 0.16f * pore;
        }
    }
    void Brush(float amount) {
        const float hair = Noise(vec3(t.q.y * 9.0f, t.q.x * 0.10f, 0.5f), 31) + 0.6f * Noise(vec3(t.q.y * 21.0f, t.q.x * 0.22f, 0.5f), 32) - 0.8f;
        s.roughness += amount * 0.30f * hair;
        s.colour *= 1.0f + amount * 0.26f * hair;
    }
    void Scores(float amount, const Mat& under) {
        for (int layer = 0; layer < 3; ++layer) {
            const float cell = layer == 0 ? 16.0f : layer == 1 ? 9.0f : 5.0f;
            const uint32_t seed = 40u + static_cast<uint32_t>(layer);
            const vec2 c = glm::floor(t.q / cell);
            const int x = static_cast<int>(c.x), y = static_cast<int>(c.y);
            if (Rand(x, y, 0, seed) > amount) continue;
            const float turn = (Rand(x, y, 3, seed) - 0.5f) * 1.5f + (Rand(x, y, 5, seed) < 0.3f ? 1.4f : 0.0f);
            const vec2 a = c + vec2(Rand(x, y, 1, seed), Rand(x, y, 2, seed));
            const vec2 b = glm::clamp(a + vec2(std::cos(turn), std::sin(turn)) * (0.25f + 0.55f * Rand(x, y, 4, seed)), c, c + 1.0f);
            const float k = 1.0f - Step(0.02f, 0.10f, Segment(t.q, a * cell, b * cell));
            Lay(under, 0.75f * k);
            s.height -= 0.010f * k;
        }
    }
    void Badge(std::string_view text, float height, const Mat& fill, float width, float depth, vec2 offset = vec2(0.0f)) {
        if (t.zone != Zone::Slide || t.side < 0.8f) return;
        const float k = 1.0f - Step(width * 0.5f - 0.05f, width * 0.5f + 0.05f, Text(Reading() - offset, text, height));
        Lay(fill, k);
        s.height -= depth * k;
    }
    float Inset(float distance, float width) const { return 1.0f - Step(width * 0.5f - 0.04f, width * 0.5f + 0.06f, std::abs(t.edge - distance)); }
    float Panel(float border) const {
        const float flat = t.zone == Zone::Barrel ? 1.0f : t.side;
        return Step(border, border + 0.12f, t.edge) * Step(0.4f, 0.8f, t.cave) * Step(0.80f, 0.90f, flat);
    }
    void Carve(const Ornament& o, float panel, const Mat& raised, const Mat& ground, float depth) {
        if (panel <= 0.0f) return;
        const float h = o.At(t.q);
        const float up = Step(0.10f, 0.42f, h);
        const float dot = Noise(vec3(t.q * 5.5f, 0.5f), 51);
        Mat g = ground;
        g.colour *= 0.70f + 0.55f * dot;
        Lay(g, panel * (1.0f - up));
        Lay(raised, panel * up);
        s.colour *= 1.0f - 0.35f * panel * up * (1.0f - Step(0.30f, 0.85f, h));
        s.height += panel * depth * (h - 1.0f + 0.12f * dot * (1.0f - up));
    }
    void Glow(float k, float phase) {
        if (k <= s.glow) return;
        s.glow = Clamp01(k);
        s.phase = Fract(phase);
    }
    FinishSample Finish() {
        if (parts.wear > 0.0f) {
            const float patch = Fbm(t.p * 0.11f, 3, 61);
            const float fine = Noise(t.p * 1.9f, 62);
            const float reach = parts.wear * std::max(0.0f, 3.2f * patch - 0.75f) * (0.45f + 1.1f * fine);
            const float k = reach > 0.01f ? 1.0f - Step(reach * 0.65f, reach + 0.05f, t.edge) : 0.0f;
            if (Metal()) {
                Lay(parts.bare, 0.9f * k);
                s.glow *= 1.0f - k;
            } else {
                s.colour = glm::mix(s.colour, s.colour * 1.35f + 0.03f, 0.6f * k);
            }
        }
        const float corner = 1.0f - Step(0.0f, 1.3f, t.cave);
        const float dirt = parts.grime * Clamp01(corner * (0.6f + 0.8f * Fbm(t.p * 0.5f, 2, 63)) + 0.8f * std::max(0.0f, 0.85f - t.shade));
        s.colour *= (1.0f - 0.72f * dirt) * glm::mix(1.0f, std::clamp(t.shade, 0.55f, 1.18f), parts.shade);
        s.colour = glm::pow(glm::clamp(s.colour, vec3(0.0f), vec3(1.0f)), vec3(0.80f));
        s.colour = glm::mix(vec3(glm::dot(s.colour, vec3(0.3f, 0.59f, 0.11f))), s.colour, 0.90f);
        if (s.tone != Tone::Clear) s.colour *= 1.0f - 0.36f * Step(0.08f, 0.26f, s.reflection);
        s.colour = glm::min(s.colour, vec3(0.93f));
        s.specular = Clamp01(s.specular * (1.0f - 0.55f * dirt));
        s.roughness = std::clamp(s.roughness + 0.30f * dirt + parts.grain * t.grain, 0.05f, 0.95f);
        return s;
    }

    bool Band(float half, bool& stripe) const {
        const float along = t.p.z - t.panel.centre.x - ahead;
        stripe = Fract((along + t.p.y * 0.9f) / 11.0f) < 0.5f;
        return t.zone == Zone::Slide && std::abs(along) < half;
    }
    void Bleed(float amount, uint32_t seed);
    float Rust(float amount, const vec3& dark, const vec3& light, uint32_t seed);
    void IvoryGrain(float amount) { s.colour *= 1.0f - amount * Step(0.45f, 0.85f, Noise(vec3(t.p.x * 2.6f, t.p.y * 2.6f, t.p.z * 0.07f), 81)); }
    void Pearl() {
        const vec3 q = t.p * 0.10f;
        const float a = Fbm(q + 1.6f * vec3(Noise(q * 2.0f, 82), Noise(q * 2.0f, 83), 0.0f), 4, 84);
        const vec3 sheen = 0.5f + 0.5f * glm::cos(kTau * (vec3(a * 2.6f) + vec3(0.0f, 0.33f, 0.67f)));
        Lay(Gloss(glm::mix(vec3(0.80f, 0.79f, 0.77f), sheen, 0.065f) * (0.86f + 0.22f * a), 0.14f), 1.0f);
    }
};

vec3 Blotches(const vec3& p, const std::array<vec3, 4>& colours, float scale, uint32_t seed, float ragged) {
    const vec3 q = vec3(p.x, p.y * 1.35f, p.z * 0.75f) / scale;
    const vec3 w = q + ragged * vec3(Fbm(q * 2.3f, 3, seed + 9), Fbm(q * 2.3f + 5.0f, 3, seed + 10), 0.0f);
    vec3 out = colours[0];
    out = glm::mix(out, colours[1], Step(0.515f, 0.525f, Fbm(w, 3, seed)));
    out = glm::mix(out, colours[2], Step(0.545f, 0.555f, Fbm(w * 1.15f + 11.0f, 3, seed + 3)));
    return glm::mix(out, colours[3], Step(0.600f, 0.610f, Fbm(w * 1.5f + 23.0f, 3, seed + 6)));
}

float Layers(const vec3& p, float thickness, float swirl, int& which) {
    const vec3 q = p * 0.055f;
    const float fold = 54.0f * swirl * (Fbm(q + 0.9f * vec3(Noise(q * 1.7f, 71), Noise(q * 1.7f, 72), Noise(q * 1.7f, 73)), 3, 74) - 0.5f);
    const float t = (p.y * 0.30f + p.x * 0.9f + fold + 0.35f * Fbm(p * 0.6f, 2, 75)) / thickness;
    which = static_cast<int>(std::floor(t));
    return Fract(t);
}

void Maker::Bleed(float amount, uint32_t seed) {
    const vec2 q = t.side > 0.6f ? vec2(t.p.z, t.p.y) : t.q;
    constexpr std::array<float, 4> kCells = {26.0f, 12.0f, 5.0f, 2.2f};
    float wet = 0.0f;
    for (size_t layer = 0; layer < kCells.size(); ++layer) {
        const float cell = kCells[layer];
        const uint32_t k = seed + static_cast<uint32_t>(layer) * 7u;
        const vec2 c = glm::floor(q / cell);
        for (int j = -1; j <= 1; ++j) {
            for (int i = -1; i <= 1; ++i) {
                const int x = static_cast<int>(c.x) + i, y = static_cast<int>(c.y) + j;
                const vec2 corner(static_cast<float>(x), static_cast<float>(y));
                if (Rand(x, y, 0, k) > amount * Step(0.35f, 0.62f, Fbm(corner * cell * 0.022f, 2, seed + 90))) continue;
                const float r = cell * (0.10f + 0.26f * Rand(x, y, 3, k));
                vec2 d = q - (corner + vec2(Rand(x, y, 1, k), Rand(x, y, 2, k))) * cell;
                const vec2 way = d / std::max(0.01f, glm::length(d));
                const float lobe = Noise(vec3(way * 3.4f, static_cast<float>(x) * 3.1f), k + 3);
                const float ragged = 0.72f + 0.34f * Noise(vec3(way * 1.4f, static_cast<float>(y) * 2.7f), k + 4) + 0.75f * lobe * lobe * lobe * lobe;
                wet = std::max(wet, 1.0f - Step(r * ragged - 0.12f, r * ragged + 0.12f, glm::length(d)));
                const float length = cell * (0.4f + 1.1f * Rand(x, y, 4, k));
                if (layer < 2 && d.y < 0.0f && -d.y < length) {
                    const float width = (0.25f + 0.45f * Rand(x, y, 5, k)) * (1.0f + 0.5f * Step(length * 0.85f, length, -d.y));
                    d.x += 0.5f * (Noise(vec3(d.y * 0.25f, static_cast<float>(x), 0.0f), k) - 0.5f);
                    wet = std::max(wet, 1.0f - Step(width - 0.12f, width + 0.08f, std::abs(d.x)));
                }
            }
        }
    }
    if (wet <= 0.0f) return;
    const float thick = Fbm(t.p * 0.16f, 3, seed + 50);
    const vec3 colour = glm::mix(vec3(0.20f, 0.022f, 0.016f), vec3(0.36f, 0.030f, 0.024f), Step(0.30f, 0.70f, thick));
    Lay({colour, 0.85f, 0.20f + 0.35f * thick, 0.14f, Tone::Clear}, 0.94f * wet);
    s.height += 0.05f * wet;
}

float Maker::Rust(float amount, const vec3& dark, const vec3& light, uint32_t seed) {
    const vec3& p = t.p;
    const float field = Fbm(p * 0.075f, 5, seed) + 0.10f * (1.0f - Step(0.0f, 3.0f, t.edge)) + 0.07f * (1.0f - Step(0.0f, 2.0f, t.cave));
    const float k = Step(1.0f - amount - 0.09f, 1.0f - amount + 0.05f, field + 0.07f * (Fbm(p * 1.4f, 3, seed + 6) - 0.5f));
    const float scale = Fbm(p * 0.9f, 4, seed + 11);
    const float broad = Fbm(p * 0.12f, 3, seed + 23);
    Lay(Paint(glm::mix(dark, light, Clamp01(0.75f * Step(0.24f, 0.78f, scale) + 1.6f * (broad - 0.42f))) * (0.86f + 0.28f * Noise(p * 3.1f, seed + 17)), 0.92f, 0.10f), k);
    s.height += k * (0.09f * (scale - 0.5f) - 0.03f) - 0.10f * k * Step(0.66f, 0.74f, Noise(p * 0.85f, seed + 19));
    return k;
}

FinishSample Factory(int id, Maker m) {
    const FinishTexel& t = m.t;
    FinishSample& s = m.s;
    const vec3& p = t.p;
    const vec2& q = t.q;
    Parts k;
    switch (id) {
    case 1:
        k = {kBlued, kBlued, kStraw, Stained({0.42f, 0.24f, 0.13f})};
        k.wood = true;
        k.wear = 0.30f;
        m.Base(k);
        s.colour *= 0.85f + 0.35f * Fbm(p * 0.05f, 2, 101);
        m.Scores(0.10f, kDarkSteel);
        break;
    case 2: {
        Mat satin = kNickel;
        satin.roughness = 0.34f;
        k = {satin, satin, kNickel, Paint({0.13f, 0.13f, 0.14f}, 0.7f)};
        k.wear = 0.0f;
        k.shade = 0.6f;
        m.Base(k);
        if (m.Large()) m.Brush(0.9f);
        break;
    }
    case 3:
        k = {Paint({0.105f, 0.108f, 0.115f}, 0.74f, 0.34f), Paint({0.125f, 0.128f, 0.135f}, 0.74f, 0.34f), kBlack, Paint({0.10f, 0.10f, 0.105f}, 0.85f)};
        k.wear = 0.42f;
        m.Base(k);
        m.Scores(0.16f, kSteel);
        break;
    case 4:
        k = {Paint({0.27f, 0.29f, 0.20f}, 0.82f, 0.34f), Paint({0.25f, 0.27f, 0.19f}, 0.82f, 0.34f), Paint({0.17f, 0.18f, 0.15f}, 0.7f, 0.4f),
             Stained({0.36f, 0.27f, 0.17f}, 0.62f)};
        k.wood = true;
        k.wear = 0.60f;
        m.Base(k);
        if (m.Metal()) {
            s.colour *= 0.86f + 0.28f * Noise(p * 6.0f, 104);
            m.Lay(kDarkSteel, 0.45f * Step(0.56f, 0.72f, Fbm(p * 0.09f, 4, 105)));
        }
        m.ahead = 0.40f * t.panel.half.x;
        m.Badge("204863", 4.2f, Paint({0.74f, 0.72f, 0.60f}, 0.8f), 0.62f, 0.0f);
        m.Scores(0.22f, kDarkSteel);
        break;
    case 5:
        k = {Paint({0.60f, 0.49f, 0.34f}, 0.76f), Paint({0.52f, 0.42f, 0.29f}, 0.76f), Paint({0.15f, 0.14f, 0.13f}, 0.6f), Paint({0.30f, 0.24f, 0.17f}, 0.86f)};
        k.bare = kDarkSteel;
        k.wear = 0.55f;
        k.grime = 0.15f;
        m.Base(k);
        s.colour *= 0.94f + 0.12f * Fbm(p * 0.2f, 3, 106);
        m.Lay(Paint({0.70f, 0.60f, 0.45f}, 0.95f, 0.08f), 0.9f * (1.0f - Step(0.2f, 2.4f, t.cave)) * Fbm(p * 0.4f, 3, 107));
        m.Scores(0.20f, kDarkSteel);
        break;
    case 6: {
        const Mat titanium{{0.44f, 0.44f, 0.46f}, 0.80f, 0.46f, 0.18f, Tone::Steel};
        k = {titanium, titanium, kDarkSteel, Paint({0.17f, 0.18f, 0.20f}, 0.8f)};
        k.wear = 0.12f;
        m.Base(k);
        if (!m.Large()) break;
        s.colour *= 0.93f + 0.14f * Noise(p * 7.0f, 108);
        if (t.zone == Zone::Frame) break;
        const float heat = Clamp01(1.0f - (std::abs(p.z - t.panel.centre.x - t.panel.half.x) + 5.0f * (Fbm(p * 0.09f, 2, 109) - 0.5f)) / 52.0f);
        if (heat <= 0.0f) break;
        constexpr std::array<vec3, 5> kRamp = {{{0.44f, 0.44f, 0.46f}, {0.62f, 0.50f, 0.26f}, {0.50f, 0.25f, 0.38f}, {0.24f, 0.22f, 0.56f}, {0.20f, 0.46f, 0.66f}}};
        const float at = heat * 3.999f;
        const size_t i = static_cast<size_t>(at);
        s.colour = glm::mix(kRamp[i], kRamp[i + 1], Step(0.0f, 1.0f, at - static_cast<float>(i)));
        s.roughness = 0.34f;
        s.tone = heat > 0.55f ? Tone::Blue : heat > 0.2f ? Tone::Gold : Tone::Steel;
        break;
    }
    case 7: {
        k = {{{0.33f, 0.33f, 0.33f}, 0.72f, 0.42f, 0.16f, Tone::Steel}, {{0.28f, 0.28f, 0.28f}, 0.72f, 0.44f, 0.15f, Tone::Steel}, kBlack, Stained({0.34f, 0.25f, 0.17f})};
        k.wood = true;
        k.wear = 0.80f;
        m.Base(k);
        if (!m.Metal()) break;
        float mark = 0.0f;
        for (int i = 0; i < 3; ++i) {
            const float a = 0.6f + 1.9f * static_cast<float>(i);
            const vec2 r(q.x * std::cos(a) - q.y * std::sin(a), q.x * std::sin(a) + q.y * std::cos(a));
            mark = std::max(mark, Step(0.70f, 0.92f, Noise(vec3(r.x * 0.55f, r.y * 5.0f, static_cast<float>(i)), 110)));
        }
        m.Lay({{0.52f, 0.52f, 0.53f}, 0.85f, 0.26f, 0.2f, Tone::Steel}, 0.55f * mark);
        s.height -= 0.006f * mark;
        break;
    }
    case 8:
        k = {Gloss({0.060f, 0.095f, 0.205f}), Gloss({0.050f, 0.070f, 0.140f}), kNickel, Paint({0.10f, 0.12f, 0.17f}, 0.7f)};
        k.wear = 0.10f;
        k.grain = 0.35f;
        m.Base(k);
        if (m.Showpiece() || t.zone == Zone::Barrel) m.Lay(kChrome, m.Inset(1.5f, 0.30f));
        break;
    case 9: {
        k = {Paint({0.125f, 0.225f, 0.150f}, 0.48f, 0.45f), Paint({0.105f, 0.185f, 0.125f}, 0.48f, 0.45f), kBrass, Stained({0.44f, 0.27f, 0.14f})};
        k.wood = true;
        k.wear = 0.40f;
        k.bare = kBrass;
        m.Base(k);
        if (m.Metal() || t.edge < 4.0f) break;
        const float cut = std::min(std::abs(Fract((q.x + q.y * 1.7f) / 1.7f) - 0.5f), std::abs(Fract((q.x - q.y * 1.7f) / 1.7f) - 0.5f));
        const float in = Step(4.0f, 4.3f, t.edge);
        s.colour *= 1.0f - in * 0.45f * (1.0f - Step(0.05f, 0.30f, cut));
        s.height += in * (0.22f * std::min(cut * 2.4f, 1.0f) - 0.10f);
        break;
    }
    case 10: {
        k = {{{0.36f, 0.36f, 0.37f}, 0.75f, 0.36f, 0.18f, Tone::Steel}, {{0.30f, 0.30f, 0.31f}, 0.75f, 0.38f, 0.16f, Tone::Steel}, kDarkSteel,
             Stained({0.20f, 0.13f, 0.09f}, 0.6f)};
        k.wood = true;
        k.wear = 0.55f;
        m.Base(k);
        if (!m.Large()) break;
        const Cells c = Worley(q / 4.6f, 112, 0.8f);
        const float bowl = 1.0f - Step(0.0f, 0.62f, c.near);
        s.height -= 0.26f * bowl;
        s.colour *= (0.88f + 0.18f * (1.0f - bowl)) * (0.94f + 0.12f * c.id);
        m.Lay(kBlack, 0.5f * Step(0.55f, 0.75f, Fbm(p * 0.13f, 4, 113)));
        break;
    }
    case 11:
        k = {kBlued, kNickel, kNickel, kIvory};
        k.wear = 0.22f;
        m.Base(k);
        if (!m.Metal()) m.Pearl();
        if (t.zone == Zone::Cylinder) m.Lay(kNickel, 1.0f);
        m.ahead = 0.40f * t.panel.half.x;
        m.Badge("POLICE", 3.6f, kNickel, 0.52f, 0.05f, {0.0f, 2.8f});
        m.Badge("204863", 2.8f, kNickel, 0.42f, 0.05f, {0.0f, -2.8f});
        break;
    default: m.Base(k); break;
    }
    return m.Finish();
}

FinishSample Tactical(int id, Maker m) {
    const FinishTexel& t = m.t;
    FinishSample& s = m.s;
    const vec3& p = t.p;
    const vec2& q = t.q;
    Parts k;
    switch (id) {
    case 12:
    case 25: {
        const bool aramid = id == 25;
        k = {Gloss({0.09f, 0.09f, 0.10f}, 0.12f), kBlack, aramid ? kBrass : kSteel, Gloss({0.09f, 0.09f, 0.10f}, 0.12f)};
        k.wear = aramid ? 0.0f : 0.08f;
        k.shade = 0.35f;
        k.grain = 0.2f;
        m.Base(k);
        if (t.zone == Zone::Small || t.zone == Zone::Frame) break;
        const vec2 c = q / (aramid ? 2.5f : 2.3f);
        const int i = static_cast<int>(std::floor(c.x)), j = static_cast<int>(std::floor(c.y));
        const bool warp = aramid ? ((i + j) & 1) == 0 : ((i + j) & 3) < 2;
        const vec2 f = glm::fract(c) - 0.5f;
        const float across = warp ? f.y : f.x;
        const float round = std::sqrt(std::max(0.0f, 1.0f - 3.4f * across * across));
        const float fibre = Noise(vec3((warp ? q.y : q.x) * 16.0f, (warp ? q.x : q.y) * 0.5f, 0.0f), 114);
        vec3 colour = aramid ? (warp ? vec3(0.60f, 0.50f, 0.27f) : vec3(0.17f, 0.155f, 0.125f)) : (warp ? vec3(0.235f, 0.240f, 0.255f) : vec3(0.085f, 0.087f, 0.095f));
        colour *= (0.42f + 0.62f * round) * (0.78f + 0.40f * fibre);
        m.Lay(Gloss(colour, aramid ? 0.34f : 0.11f), 1.0f);
        s.height += (aramid ? 0.10f : 0.012f) * round;
        break;
    }
    case 13: {
        k = {Paint({0.40f, 0.41f, 0.43f}), Paint({0.17f, 0.175f, 0.185f}), kBlack, Paint({0.14f, 0.145f, 0.155f}, 0.8f)};
        k.wear = 0.40f;
        m.Base(k);
        if (t.zone != Zone::Small && t.zone != Zone::Grip) {
            const vec2 c = glm::floor(q / 1.7f);
            const int x = static_cast<int>(c.x), y = static_cast<int>(c.y);
            const vec2 big = (c + 1.6f * vec2(Rand(x, y, 1, 115), Rand(x, y, 2, 115))) * vec2(0.085f, 0.15f);
            const float a = Fbm(big, 3, 116);
            s.colour = a > 0.60f ? vec3(0.66f, 0.67f, 0.68f) : a > 0.49f ? vec3(0.43f, 0.44f, 0.46f) : vec3(0.26f, 0.27f, 0.29f);
            if (Fbm(big + 9.0f, 3, 117) > 0.58f) s.colour = vec3(0.115f, 0.12f, 0.13f);
        }
        m.Scores(0.14f, kDarkSteel);
        break;
    }
    case 14:
    case 18: {
        const bool desert = id == 18;
        k = {Paint(vec3(0.3f), 0.80f, 0.22f), Paint(desert ? vec3(0.42f, 0.33f, 0.23f) : vec3(0.15f, 0.16f, 0.11f), 0.8f), kBlack,
             Paint(desert ? vec3(0.36f, 0.28f, 0.19f) : vec3(0.13f, 0.12f, 0.09f), 0.86f)};
        k.wear = 0.50f;
        m.Base(k);
        if (t.zone != Zone::Small && t.zone != Zone::Grip && (!desert || t.zone != Zone::Frame)) {
            if (desert) {
                s.colour = Blotches(p, {{{0.70f, 0.59f, 0.43f}, {0.55f, 0.43f, 0.29f}, {0.40f, 0.28f, 0.18f}, {0.40f, 0.28f, 0.18f}}}, 24.0f, 130, 0.35f);
                const Cells c = Worley(q / 9.0f, 131);
                const float r = c.near * 9.0f, size = 0.9f + 1.1f * c.id;
                if (c.id > 0.35f && r < size) s.colour = r < size * 0.62f && c.offset.y > -0.05f ? vec3(0.76f, 0.68f, 0.54f) : vec3(0.10f, 0.08f, 0.065f);
            } else {
                s.colour = Blotches(p, {{{0.47f, 0.42f, 0.29f}, {0.22f, 0.29f, 0.15f}, {0.23f, 0.16f, 0.10f}, {0.075f, 0.075f, 0.070f}}}, 21.0f, 120, 0.55f);
            }
        }
        m.Scores(0.16f, kDarkSteel);
        break;
    }
    case 15:
        k = {Paint({0.80f, 0.82f, 0.84f}, 0.58f, 0.40f), Paint({0.36f, 0.39f, 0.43f}, 0.62f), kBlack, Paint({0.70f, 0.72f, 0.75f}, 0.74f)};
        k.bare = kDarkSteel;
        k.wear = 0.90f;
        k.grime = 0.6f;
        m.Base(k);
        if (t.zone != Zone::Small && t.zone != Zone::Frame) {
            const vec3 w = vec3(p.x, p.y * 1.4f, p.z * 0.6f) / 17.0f;
            const float a = Fbm(w + 0.5f * Fbm(w * 2.0f, 3, 140), 3, 141);
            s.colour = glm::mix(s.colour, vec3(0.55f, 0.60f, 0.66f), Step(0.53f, 0.55f, a));
            s.colour = glm::mix(s.colour, vec3(0.36f, 0.41f, 0.47f), Step(0.61f, 0.63f, a));
        }
        m.Scores(0.22f, kDarkSteel);
        break;
    case 16:
    case 17: {
        const bool red = id == 17;
        k = {Paint(red ? vec3(0.095f, 0.090f, 0.095f) : vec3(0.088f, 0.092f, 0.104f), 0.66f), Paint({0.105f, 0.105f, 0.112f}, 0.66f),
             red ? Gloss({0.50f, 0.045f, 0.045f}) : kBlack, Paint({0.105f, 0.095f, 0.098f}, 0.82f)};
        k.wear = 0.20f;
        m.Base(k);
        if (!m.Showpiece() && t.zone != Zone::Barrel && t.zone != Zone::Forend) break;
        const float at = (q.x + 0.55f * q.y + 6.0f * (Fbm(q * 0.05f, 2, 150) - 0.5f)) / (red ? 9.0f : 7.5f);
        const int stripe = static_cast<int>(std::floor(at));
        const float middle = 9.0f * (Rand(stripe, 0, 0, 151) - 0.5f) + (t.side > 0.5f ? t.panel.centre.y : 0.0f);
        const float reach = 1.0f - std::abs((t.side > 0.5f ? p.y : q.y) - middle) / (12.0f + 9.0f * Rand(stripe, 1, 0, 151));
        const float width = (red ? 0.26f : 0.34f) * std::sqrt(std::max(0.0f, reach)) * (0.75f + 0.5f * Noise(vec3(q * 0.45f, 0.0f), 152));
        const float off = std::abs(Fract(at) - 0.5f);
        const float in = 1.0f - Step(width - 0.02f, width + 0.02f, off);
        m.Lay(red ? Gloss({0.66f, 0.055f, 0.050f}, 0.24f) : Mat{{0.46f, 0.49f, 0.55f}, 0.95f, 0.22f, 0.30f, Tone::Steel}, in);
        s.height -= (red ? 0.16f : 0.07f) * in * Clamp01(1.0f - off / std::max(width, 0.01f));
        break;
    }
    case 19:
    case 24: {
        const bool night = id == 24;
        const vec3 line = night ? vec3(0.42f, 0.94f, 0.55f) : vec3(0.16f, 0.52f, 0.92f);
        k = {Paint(night ? vec3(0.100f, 0.115f, 0.108f) : vec3(0.175f, 0.195f, 0.225f), 0.52f, 0.5f), kBlack, night ? Paint(line, 0.5f) : kFireBlue,
             Paint({0.105f, 0.112f, 0.120f}, 0.82f)};
        k.wear = 0.25f;
        m.Base(k);
        if (night && t.zone == Zone::Small) m.Glow(0.25f, 0.2f);
        if (!m.Large() && t.zone != Zone::Forend) break;
        float cell = 0.0f;
        const float in = 6.4f * Hex(q / 6.4f, cell);
        const float free = Step(0.9f, 1.1f, t.edge);
        const float pocket = Step(0.42f, 0.62f, in) * free;
        s.height -= 0.30f * pocket;
        s.colour *= 1.0f - 0.38f * pocket;
        if (cell > (night ? 0.62f : 0.80f)) {
            const float rim = free * Step(0.50f, 0.58f, in) * (1.0f - Step(0.80f, 0.90f, in));
            m.Lay(night ? Paint(line, 0.6f) : Gloss(line), rim);
            if (night) m.Glow(0.75f * rim, cell * 7.0f);
        }
        break;
    }
    case 20: {
        const vec3 yellow(0.86f, 0.60f, 0.060f), black(0.07f, 0.07f, 0.072f);
        k = {Paint({0.115f, 0.115f, 0.120f}, 0.6f, 0.4f), Paint({0.13f, 0.13f, 0.135f}, 0.6f, 0.4f), Paint(yellow, 0.45f, 0.45f), Paint({0.12f, 0.12f, 0.125f}, 0.84f)};
        k.wear = 0.55f;
        k.grime = 0.6f;
        m.Base(k);
        const float half = std::min(26.0f, t.panel.half.x * 0.55f);
        bool stripe = false;
        if (m.Band(half, stripe)) m.Lay(Paint(stripe ? yellow : black, 0.5f, 0.42f), 1.0f);
        if ((t.zone == Zone::Barrel || t.zone == Zone::Forend) && Fract((p.z + 9.0f) / 120.0f) < 0.16f) {
            m.Lay(Paint(Fract((p.z + q.y * 0.9f) / 7.0f) < 0.5f ? yellow : black, 0.5f, 0.42f), 1.0f);
        }
        m.Badge("204863", 3.0f, Paint({0.82f, 0.80f, 0.72f}, 0.6f), 0.42f, 0.0f, {half + 14.0f, 0.0f});
        m.Scores(0.30f, kDarkSteel);
        break;
    }
    case 21: {
        k = {Paint({0.20f, 0.215f, 0.235f}), Paint({0.135f, 0.14f, 0.15f}), kBlack, Paint({0.13f, 0.135f, 0.145f}, 0.82f)};
        k.wear = 0.25f;
        m.Base(k);
        if (!m.Large() && t.zone != Zone::Forend) break;
        const Cells c = Worley(vec2(0.88f * q.x - 0.47f * q.y, 0.47f * q.x + 0.88f * q.y) / vec2(19.0f, 7.5f), 160, 0.98f);
        constexpr std::array<vec3, 5> kShards = {{{0.085f, 0.090f, 0.100f}, {0.190f, 0.205f, 0.225f}, {0.310f, 0.335f, 0.360f}, {0.450f, 0.475f, 0.500f}, {0.130f, 0.165f, 0.205f}}};
        s.colour = kShards[static_cast<size_t>(c.id * 4.99f)];
        s.roughness = c.id > 0.6f ? 0.42f : 0.70f;
        break;
    }
    case 22: {
        k = {Paint({0.23f, 0.24f, 0.17f}, 0.7f), Paint({0.17f, 0.18f, 0.13f}, 0.7f), kDarkSteel, Stained({0.21f, 0.17f, 0.10f}, 0.7f)};
        k.wood = true;
        k.wear = 0.35f;
        k.grime = 0.8f;
        m.Base(k);
        m.Rust(0.42f, {0.15f, 0.095f, 0.055f}, {0.30f, 0.18f, 0.09f}, 170);
        const float damp = Fbm(p * 0.06f, 4, 171) + 0.10f * (1.0f - Step(0.0f, 3.5f, t.cave)) + 0.05f * t.n.y;
        const float moss = Step(0.52f, 0.58f, damp + 0.10f * (Fbm(p * 1.3f, 3, 172) - 0.5f));
        const float tuft = Noise(p * 3.6f, 173);
        m.Lay(Paint(glm::mix(vec3(0.11f, 0.17f, 0.045f), vec3(0.32f, 0.42f, 0.12f), tuft), 0.96f, 0.06f), moss);
        s.height += moss * (0.16f + 0.26f * tuft);
        const Cells c = Worley(q / 7.0f, 174);
        const float lichen = c.id > 0.72f ? 1.0f - Step(0.22f, 0.30f, c.near + 0.16f * Fbm(q * 0.8f, 3, 175)) : 0.0f;
        m.Lay(Paint(vec3(0.60f, 0.66f, 0.52f) * (0.75f + 0.4f * Noise(p * 2.2f, 176)), 0.95f, 0.05f), lichen * (1.0f - moss));
        break;
    }
    case 23: {
        const Mat black = Paint({0.115f, 0.112f, 0.115f}, 0.60f, 0.42f);
        k = {black, black, kCopper, Paint({0.12f, 0.11f, 0.105f}, 0.84f), kCopper};
        k.bare = kCopper;
        k.wear = 0.45f;
        m.Base(k);
        if (t.zone == Zone::Cylinder) m.Lay(kCopper, 1.0f);
        if (t.zone != Zone::Slide) break;
        m.Lay(kCopper, m.Inset(2.0f, 0.45f));
        const float cut = Fract((p.z - 0.8f * p.y) / 9.0f);
        const float ends = std::abs(p.z - t.panel.centre.x) > 0.4f * t.panel.half.x ? 1.0f : 0.0f;
        const float slot = Step(0.0f, 0.02f, cut) * (1.0f - Step(0.30f, 0.32f, cut)) * m.Panel(3.4f) * ends;
        m.Lay(kCopper, slot);
        s.height -= 0.25f * slot;
        break;
    }
    default: m.Base(k); break;
    }
    return m.Finish();
}

FinishSample Artisan(int id, Maker m) {
    const FinishTexel& t = m.t;
    FinishSample& s = m.s;
    const vec3& p = t.p;
    const vec2& q = t.q;
    const bool shown = m.Showpiece() || t.zone == Zone::Barrel;
    Parts k;
    switch (id) {
    case 26:
    case 39: {
        const bool copper = id == 39;
        const Mat bright = copper ? kCopper : Mat{{0.66f, 0.66f, 0.67f}, 0.95f, 0.20f, 0.32f, Tone::Steel};
        const Mat dark = copper ? Mat{{0.19f, 0.115f, 0.090f}, 0.70f, 0.40f, 0.15f, Tone::Copper} : Mat{{0.17f, 0.17f, 0.185f}, 0.70f, 0.40f, 0.15f, Tone::Steel};
        k = {bright, copper ? kBlack : kBlued, copper ? kCopper : kSteel, Stained(copper ? vec3(0.27f, 0.14f, 0.09f) : vec3(0.33f, 0.13f, 0.08f), 0.30f)};
        k.wood = true;
        k.wear = 0.06f;
        k.shade = 0.45f;
        m.Base(k);
        if (!shown) break;
        int layer = 0;
        const float in = Layers(p, copper ? 2.3f : 1.8f, 1.0f, layer);
        const float width = 0.34f + 0.30f * Rand(layer, 0, 0, 180);
        const float lit = Step(0.0f, 0.10f, in) * (1.0f - Step(width, width + 0.10f, in));
        m.Lay(dark, 1.0f);
        m.Lay(bright, lit);
        s.colour *= 0.86f + 0.28f * Noise(vec3(q.x * 0.5f, q.y * 6.0f, 0.0f), 181);
        s.height += 0.035f * lit;
        break;
    }
    case 27: {
        k = {kDarkSteel, kDarkSteel, kFireBlue, Stained({0.42f, 0.24f, 0.12f}, 0.30f), kBlued};
        k.wood = true;
        k.wear = 0.08f;
        k.shade = 0.5f;
        m.Base(k);
        if (!m.Showpiece() && t.zone != Zone::Frame) break;
        const vec3 w = p * 0.052f;
        const vec3 bent = w + 1.5f * vec3(Fbm(w * 1.4f, 3, 190), Fbm(w * 1.4f + 4.0f, 3, 191), Fbm(w * 1.4f + 8.0f, 3, 192));
        constexpr std::array<vec3, 8> kRamp = {{{0.50f, 0.52f, 0.54f}, {0.30f, 0.42f, 0.56f}, {0.13f, 0.21f, 0.47f}, {0.27f, 0.17f, 0.38f},
                                                {0.44f, 0.24f, 0.17f}, {0.68f, 0.47f, 0.22f}, {0.60f, 0.56f, 0.46f}, {0.34f, 0.45f, 0.54f}}};
        const float at = Clamp01((Fbm(bent, 4, 193) - 0.28f) / 0.46f) * 6.999f;
        const size_t i = static_cast<size_t>(at);
        const vec3 colour = glm::mix(kRamp[i], kRamp[i + 1], Step(0.15f, 0.85f, at - static_cast<float>(i)));
        const Tone tone = i >= 1 && i <= 3 ? Tone::Blued : i == 4 || i == 5 ? Tone::Gold : Tone::Steel;
        m.Lay({colour * (0.84f + 0.30f * Fbm(p * 0.8f, 3, 194)), 0.95f, 0.20f, 0.32f, tone}, 1.0f);
        break;
    }
    case 28: {
        const Mat deep{{0.50f, 0.32f, 0.09f}, 1.0f, 0.46f, 0.2f, Tone::Gold};
        k = {kGold, kGold, kGold, kIvory};
        k.wear = 0.0f;
        k.shade = 0.5f;
        k.grain = 0.35f;
        m.Base(k);
        if (!m.Metal()) m.IvoryGrain(0.12f);
        if (!m.Showpiece()) break;
        const float line = std::max(m.Inset(1.3f, 0.24f), m.Inset(2.1f, 0.24f));
        m.Lay(deep, line);
        s.height -= 0.07f * line;
        m.Carve(Scrollwork(), m.Panel(2.9f), kGold, deep, 0.11f);
        break;
    }
    case 29: {
        k = {kChrome, kChrome, kBlackGloss, Paint({0.085f, 0.085f, 0.090f}, 0.6f, 0.5f)};
        k.wear = 0.0f;
        k.shade = 0.35f;
        k.grain = 0.10f;
        m.Base(k);
        if (t.zone != Zone::Slide) break;
        const float line = m.Inset(1.6f, 0.36f);
        m.Lay(kBlackGloss, line);
        s.height -= 0.05f * line;
        break;
    }
    case 30:
    case 31:
    case 34: {
        Mat raised = kRose, ground{{0.36f, 0.17f, 0.13f}, 0.6f, 0.5f, 0.1f, Tone::Rose};
        if (id == 30) {
            k = {kRose, kRose, kGold, kIvory};
        } else if (id == 31) {
            raised = {{0.66f, 0.66f, 0.65f}, 0.95f, 0.22f, 0.34f, Tone::Nickel};
            ground = {{0.15f, 0.15f, 0.155f}, 0.5f, 0.55f, 0.05f, Tone::Steel};
            k = {raised, raised, kBlued, Stained({0.32f, 0.12f, 0.08f}, 0.28f)};
            k.wood = true;
        } else {
            raised = kGold;
            ground = kBlackGloss;
            k = {kBlackGloss, kBlackGloss, kGold, Gloss({0.075f, 0.075f, 0.080f}, 0.2f)};
        }
        k.wear = 0.0f;
        k.shade = 0.4f;
        k.grain = 0.3f;
        m.Base(k);
        if (id == 30 && !m.Metal()) m.Pearl();
        if (m.Showpiece()) {
            const float line = std::max(m.Inset(1.2f, 0.26f), id == 34 ? m.Inset(1.9f, 0.14f) : 0.0f);
            m.Lay(id == 34 ? raised : ground, line);
            s.height -= 0.05f * line;
        }
        const bool cut = t.zone != Zone::Barrel || std::abs(p.z - t.panel.centre.x) > t.panel.half.x - 45.0f;
        if (cut && (shown || (id != 34 && t.zone == Zone::Frame))) m.Carve(Scrollwork(), m.Panel(2.3f), raised, ground, id == 34 ? 0.05f : 0.12f);
        break;
    }
    case 32: {
        k = {kIvory, kGold, kGold, Stained({0.36f, 0.19f, 0.11f}, 0.28f)};
        k.wood = true;
        k.wear = 0.0f;
        k.shade = 0.5f;
        k.grain = 0.3f;
        m.Base(k);
        if (!shown) break;
        m.IvoryGrain(0.16f);
        const float age = Fbm(p * 0.045f, 4, 200);
        s.colour = glm::mix(s.colour, vec3(0.68f, 0.52f, 0.31f), 0.55f * Step(0.50f, 0.72f, age));
        s.colour *= 1.0f - 0.45f * (1.0f - Step(0.002f, 0.007f, std::abs(Fbm(p * 0.07f, 4, 201) - 0.5f))) * Step(0.45f, 0.55f, age);
        if (t.zone == Zone::Slide) m.Lay(kGold, std::max(1.0f - Step(1.20f, 1.30f, t.edge), m.Inset(2.3f, 0.30f)));
        break;
    }
    case 33: {
        k = {Gloss({0.06f, 0.30f, 0.20f}, 0.13f), kGold, kGold, Gloss({0.050f, 0.13f, 0.095f}, 0.2f)};
        k.wear = 0.0f;
        k.shade = 0.35f;
        k.grain = 0.2f;
        m.Base(k);
        if (!shown) break;
        const Cells c = Worley(q / 17.0f + 0.5f * vec2(Fbm(q * 0.05f, 3, 210), Fbm(q * 0.05f + 7.0f, 3, 211)), 212);
        const float ring = c.near * 9.0f + 1.6f * Fbm(q * 0.11f, 3, 213);
        const float band = 0.5f + 0.5f * std::sin(kTau * ring), fine = 0.5f + 0.5f * std::sin(kTau * ring * 3.0f + 1.0f);
        s.colour = glm::mix(vec3(0.020f, 0.150f, 0.105f), vec3(0.16f, 0.56f, 0.39f), band * (0.75f + 0.25f * fine));
        if (t.zone == Zone::Slide) m.Lay(kGold, m.Inset(1.3f, 0.42f));
        break;
    }
    case 35:
    case 36: {
        const bool cobalt = id == 35;
        const Mat dye{cobalt ? vec3(0.050f, 0.200f, 0.620f) : vec3(0.330f, 0.110f, 0.560f), 1.0f, 0.26f, 0.32f, cobalt ? Tone::Blue : Tone::Violet};
        Mat dim = dye;
        dim.colour *= 0.42f;
        k = {dye, cobalt ? kBlack : dim, kChrome, Paint({0.11f, 0.11f, 0.13f}, 0.8f)};
        k.wear = 0.0f;
        k.shade = 0.5f;
        m.Base(k);
        if (shown) {
            if (!cobalt) s.colour = glm::mix(vec3(0.200f, 0.130f, 0.480f), vec3(0.600f, 0.230f, 0.440f), Step(0.0f, 1.0f, t.along));
            m.Brush(0.45f);
        }
        if (m.Showpiece() || t.zone == Zone::Frame) m.Lay(kChrome, 1.0f - Step(0.34f, 0.44f, t.edge));
        break;
    }
    case 37: {
        k = {Gloss({0.42f, 0.030f, 0.028f}, 0.09f), Gloss({0.070f, 0.040f, 0.040f}, 0.10f), kGold, Gloss({0.070f, 0.045f, 0.045f}, 0.12f)};
        k.wear = 0.0f;
        k.shade = 0.35f;
        k.grain = 0.12f;
        m.Base(k);
        if (!m.Large() && t.zone != Zone::Forend) break;
        const float thick = Step(0.44f, 0.66f, Fbm(p * 0.028f + vec3(0.0f, 0.0f, 3.0f), 3, 220));
        for (const float size : {2.6f, 1.2f}) {
            const Cells c = Worley(q / size, 221 + static_cast<uint32_t>(size * 10.0f), 0.95f);
            const float r = 0.20f + 0.10f * c.id;
            if (c.id < 0.16f + 0.50f * thick) m.Lay(kGold, 0.9f * (1.0f - Step(r, r + 0.04f, c.near)));
        }
        s.colour = glm::mix(s.colour, s.colour * vec3(0.55f, 0.35f, 0.35f), 0.5f * Fbm(p * 0.06f, 3, 223));
        break;
    }
    default: m.Base(k); break;
    }
    return m.Finish();
}

FinishSample Verdigris(bool plague, Maker m) {
    const FinishTexel& t = m.t;
    FinishSample& s = m.s;
    const vec3& p = t.p;
    const Mat metal = plague ? kCopper : kBronze;
    Parts k = {metal, metal, metal, Stained(plague ? vec3(0.15f, 0.12f, 0.085f) : vec3(0.31f, 0.19f, 0.11f), 0.5f)};
    k.wood = true;
    k.bare = metal;
    k.bare.colour *= 1.2f;
    k.wear = 0.75f;
    k.grime = 0.3f;
    m.Base(k);
    if (m.Metal()) {
        s.colour *= 0.62f + 0.6f * Fbm(p * 0.10f, 4, 230);
        const float run = Noise(vec3(p.z * 0.8f, p.y * 0.07f, p.x * 0.4f), 231);
        const float field = Fbm(p * 0.065f, 5, 232) + 0.22f * (1.0f - Step(0.0f, 2.8f, t.cave)) + 0.14f * (run - 0.5f) + (plague ? 0.10f : -0.015f);
        const float crust = Step(0.50f, 0.60f, field);
        const float chalk = 0.55f * Fbm(p * 0.7f, 4, 233) + 0.45f * Fbm(p * 0.14f, 3, 234);
        const vec3 deep = plague ? vec3(0.150f, 0.310f, 0.270f) : vec3(0.160f, 0.250f, 0.215f), pale = plague ? vec3(0.42f, 0.66f, 0.57f) : vec3(0.37f, 0.53f, 0.46f);
        m.Lay(Paint(glm::mix(deep, pale, Step(0.28f, 0.74f, chalk)), 0.93f, 0.10f), crust);
        m.Lay(Paint({0.12f, 0.075f, 0.055f}, 0.7f, 0.3f), 0.7f * Step(0.43f, 0.49f, field) * (1.0f - crust));
        s.height += crust * 0.13f * chalk;
    }
    return m.Finish();
}

FinishSample Horror(int id, Maker m) {
    const FinishTexel& t = m.t;
    FinishSample& s = m.s;
    const vec3& p = t.p;
    const vec2& q = t.q;
    const bool shown = m.Showpiece() || t.zone == Zone::Barrel;
    const bool wide = m.Large() || t.zone == Zone::Forend;
    Parts k;
    switch (id) {
    case 40:
        k = {{{0.40f, 0.40f, 0.41f}, 0.85f, 0.30f, 0.22f, Tone::Steel}, kDarkSteel, kBlack, Stained({0.30f, 0.18f, 0.11f}, 0.55f)};
        k.wood = true;
        k.wear = 0.45f;
        k.grime = 0.8f;
        m.Base(k);
        m.Scores(0.35f, kSteel);
        m.Rust(0.36f, {0.13f, 0.07f, 0.05f}, {0.30f, 0.15f, 0.08f}, 240);
        m.Bleed(0.95f, 241);
        break;
    case 41: {
        k = {{{0.27f, 0.26f, 0.25f}, 0.55f, 0.52f, 0.08f, Tone::Steel}, {{0.24f, 0.23f, 0.22f}, 0.55f, 0.52f, 0.08f, Tone::Steel},
             {{0.22f, 0.20f, 0.18f}, 0.5f, 0.55f, 0.06f, Tone::Steel}, Stained({0.19f, 0.14f, 0.10f}, 0.85f)};
        k.wood = true;
        k.wear = 0.15f;
        k.grime = 0.8f;
        m.Base(k);
        if (m.Metal()) {
            const float paint = Step(0.55f, 0.57f, Fbm(p * 0.07f, 5, 250));
            m.Lay(Paint({0.40f, 0.42f, 0.37f}, 0.75f), paint);
            s.height += 0.09f * paint;
            const float eaten = m.Rust(0.545f, {0.190f, 0.105f, 0.070f}, {0.420f, 0.225f, 0.110f}, 251);
            m.Lay(Paint({0.30f, 0.14f, 0.065f}, 0.9f, 0.1f), 0.45f * (1.0f - eaten) * Step(0.60f, 0.85f, Noise(vec3(p.z * 1.1f, p.y * 0.05f, p.x), 252)));
        } else {
            const float split = 1.0f - Step(0.006f, 0.022f, std::abs(Noise(vec3(p.x * 0.8f, p.y * 0.8f, p.z * 0.035f), 253) - 0.5f));
            s.colour *= 1.0f - 0.6f * split;
            s.height -= 0.12f * split;
        }
        break;
    }
    case 42: {
        k = {Paint({0.62f, 0.63f, 0.63f}, 0.88f, 0.12f), Paint({0.40f, 0.41f, 0.42f}, 0.88f, 0.12f), kBlack, Paint({0.17f, 0.17f, 0.175f}, 0.92f)};
        k.bare = kDarkSteel;
        k.wear = 0.5f;
        m.Base(k);
        if (!wide) break;
        const float bank = Fbm(vec3(p.x, p.y * 2.2f, p.z) * 0.030f, 4, 264);
        s.colour *= 0.72f + 0.52f * Step(0.30f, 0.70f, bank);
        const float loose = Fbm(q * 0.055f, 5, 263) + 0.10f * (Fbm(q * 0.9f, 3, 266) - 0.5f) + 0.05f * (1.0f - Step(0.0f, 4.0f, t.edge));
        const float off = Step(0.560f, 0.572f, loose);
        const float rim = Step(0.515f, 0.560f, loose) * (1.0f - off);
        const Cells c = Worley((q + 2.2f * vec2(Fbm(q * 0.30f, 3, 260), Fbm(q * 0.30f + 5.0f, 3, 261))) / 5.2f, 262);
        const float crack = (1.0f - Step(0.02f, 0.10f, 5.2f * c.border)) * Step(0.47f, 0.54f, loose) * (1.0f - off);
        s.colour *= 1.0f + 0.16f * rim;
        s.height += 0.16f * rim - 0.10f * off;
        m.Lay(Paint(glm::mix(vec3(0.060f, 0.058f, 0.060f), vec3(0.18f, 0.17f, 0.165f), Fbm(p * 0.9f, 4, 265)), 0.9f, 0.15f), std::max(off, 0.85f * crack));
        break;
    }
    case 43: {
        k = {Paint({0.30f, 0.030f, 0.028f}, 0.50f, 0.42f), Stained({0.17f, 0.080f, 0.050f}, 0.34f), kBrass, Stained({0.22f, 0.090f, 0.055f}, 0.34f)};
        k.wood = true;
        k.wear = 0.25f;
        k.bare = kDarkSteel;
        k.grime = 0.8f;
        m.Base(k);
        if (!shown) break;
        const float h = Damask().At(q);
        m.Lay(Mat{{0.52f, 0.070f, 0.055f}, 0.75f, 0.26f, 0.2f, Tone::Red}, Step(0.15f, 0.55f, h));
        s.height += 0.06f * h;
        s.colour *= 1.0f - 0.65f * Step(0.50f, 0.70f, Fbm(vec3(p.x, p.y * 0.5f, p.z) * 0.06f, 4, 270));
        if (t.zone == Zone::Slide) m.Lay(kBrass, m.Inset(1.1f, 0.34f));
        break;
    }
    case 44: {
        k = {Paint({0.66f, 0.63f, 0.57f}, 0.95f, 0.08f), Paint({0.46f, 0.43f, 0.38f}, 0.95f, 0.08f), kDarkSteel, Paint({0.24f, 0.21f, 0.18f}, 0.92f)};
        k.wear = 0.0f;
        k.grime = 0.9f;
        m.Base(k);
        if (wide) {
            const vec2 th = q / 0.42f;
            const bool over = ((static_cast<int>(std::floor(th.x)) + static_cast<int>(std::floor(th.y))) & 1) == 0;
            const vec2 f = glm::fract(th) - 0.5f;
            const float thread = 1.0f - 2.4f * (over ? f.y * f.y : f.x * f.x);
            const float fold = Fbm(vec3(p.z * 0.07f, p.y * 0.02f, p.x * 0.05f), 3, 280);
            s.colour *= (0.72f + 0.32f * thread) * (0.70f + 0.62f * fold);
            s.height += 0.05f * thread + 0.9f * fold;
            const float up = p.y - (t.panel.centre.y - t.panel.half.y) - 1.0f;
            const float hem = 7.0f + 1.4f * std::cos(p.z / 6.5f * kTau);
            if (t.zone == Zone::Slide && t.side > 0.7f && up < hem) {
                const vec2 r((Fract(p.z / 6.5f) - 0.5f) * 6.5f, up - 3.4f);
                const float l = glm::length(r), petals = 1.35f + 0.75f * std::cos(std::atan2(r.y, r.x) * 6.0f);
                const bool net = l > 2.75f && std::min(Fract((p.z + up) / 1.1f), Fract((p.z - up) / 1.1f)) < 0.26f;
                if (net || std::abs(l - petals) < 0.24f || l < 0.42f || std::abs(l - 2.75f) < 0.20f || hem - up < 0.45f) {
                    s.colour = vec3(0.74f, 0.70f, 0.62f) * (0.8f + 0.3f * thread);
                    s.height += 0.10f;
                } else {
                    m.Lay(Paint({0.085f, 0.075f, 0.070f}, 0.9f, 0.1f), 1.0f);
                    s.height -= 0.12f;
                }
            }
            const float stain = Fbm(p * 0.042f, 4, 281);
            const float ring = 1.0f - Step(0.0f, 0.03f, std::abs(stain - 0.56f));
            s.colour = glm::mix(s.colour, s.colour * vec3(0.62f, 0.46f, 0.32f), std::min(1.0f, 0.75f * Step(0.54f, 0.60f, stain) + 0.35f * ring));
        }
        m.Bleed(0.60f, 282);
        break;
    }
    case 45: {
        k = {Paint({0.40f, 0.32f, 0.22f}, 0.6f, 0.35f), kDarkSteel, kBlack, Stained({0.24f, 0.17f, 0.11f}, 0.55f)};
        k.wood = true;
        k.bare = kDarkSteel;
        k.wear = 0.4f;
        k.grime = 0.6f;
        m.Base(k);
        if (!shown && t.zone != Zone::Forend) break;
        constexpr vec2 kPitch(15.0f, 11.0f), kHalf(11.5f, 8.6f);
        const vec2 cell = glm::floor(q / kPitch);
        float top = -1.0f, gap = -1.0f, id = 0.0f;
        vec2 r(0.0f);
        for (int j = -1; j <= 1; ++j) {
            for (int i = -1; i <= 1; ++i) {
                const int x = static_cast<int>(cell.x) + i, y = static_cast<int>(cell.y) + j;
                const float order = Rand(x, y, 0, 290);
                if (order < top) continue;
                const float turn = (Rand(x, y, 1, 290) - 0.5f) * 0.75f;
                const vec2 d = q - (vec2(static_cast<float>(x), static_cast<float>(y)) + 0.5f + 0.3f * vec2(Rand(x, y, 2, 290) - 0.5f, Rand(x, y, 3, 290) - 0.5f)) * kPitch;
                const vec2 at(d.x * std::cos(turn) + d.y * std::sin(turn), d.y * std::cos(turn) - d.x * std::sin(turn));
                const float rip = kHalf.x * (0.30f + 0.9f * Rand(x, y, 4, 290)) - (at.x + 0.35f * at.y + 2.2f * (Fbm(at * 0.5f + order * 50.0f, 4, 291) - 0.5f));
                const vec2 in = kHalf - glm::abs(at);
                const float inside = std::min(rip, std::min(in.x, in.y));
                if (inside < 0.0f) continue;
                top = order;
                id = Rand(x, y, 5, 290);
                gap = inside;
                r = at;
            }
        }
        if (top < 0.0f) break;
        const float light = 0.30f + 0.55f * Step(-9.0f, 10.0f, r.x + 6.0f * (Fbm(r * 0.12f + id * 40.0f, 3, 293) - 0.5f));
        const float stand = 7.0f * (Rand(static_cast<int>(id * 1000.0f), 0, 0, 297) - 0.5f);
        const float body = std::min(glm::length((r - vec2(stand, 2.6f)) / vec2(1.4f, 1.8f)), glm::length((r - vec2(stand, -5.4f)) / vec2(3.0f, 6.4f))) - 1.0f;
        const float tone = light * (0.80f + 0.4f * Fbm(r * 0.28f + id * 90.0f, 3, 294)) * (0.22f + 0.78f * Step(-0.05f, 0.25f, body)) * (0.94f + 0.12f * Noise(p * 5.0f, 295));
        const vec2 to_edge = kHalf - glm::abs(r);
        const float frame = 1.0f - Step(0.85f, 0.95f, std::min(to_edge.x, to_edge.y));
        m.Lay(Paint(glm::mix(vec3(0.115f, 0.085f, 0.065f), vec3(0.76f, 0.66f, 0.50f), Clamp01(tone)), 0.42f, 0.5f), 1.0f);
        m.Lay(Paint(vec3(0.80f, 0.75f, 0.64f) * (0.85f + 0.2f * Fbm(p * 0.3f, 3, 298)), 0.8f, 0.2f), std::max(frame, 1.0f - Step(0.35f, 0.60f, gap)));
        m.Lay(Paint({0.13f, 0.11f, 0.09f}, 0.8f, 0.2f), 0.75f * (1.0f - Step(0.0f, 0.12f, gap)));
        s.height += 0.10f * Step(0.0f, 0.16f, gap) + 0.02f * top;
        if (id > 0.45f && id < 0.70f) {
            const float line = std::abs(Fract((r.x * 0.9f + r.y * (Rand(static_cast<int>(r.y * 0.7f), 0, 0, 296) - 0.5f)) / 1.1f) - 0.5f);
            m.Lay(Paint({0.52f, 0.055f, 0.045f}, 0.6f), (1.0f - Step(0.06f, 0.12f, line)) * (1.0f - Step(2.2f, 2.6f, glm::length(r - vec2(stand, 2.6f)))));
        }
        break;
    }
    case 46:
        k = {Gloss({0.76f, 0.75f, 0.70f}, 0.13f), Gloss({0.66f, 0.65f, 0.60f}, 0.15f), kNickel, Gloss({0.60f, 0.585f, 0.54f}, 0.16f)};
        k.bare = Paint({0.12f, 0.085f, 0.065f}, 0.8f, 0.2f);
        k.wear = 0.85f;
        k.grime = 0.9f;
        k.grain = 0.2f;
        m.Base(k);
        if (t.zone != Zone::Small) {
            const Cells c = Worley((q + 1.6f * vec2(Fbm(q * 0.22f, 3, 300), Fbm(q * 0.22f + 5.0f, 3, 301))) / 6.5f, 302);
            s.colour = glm::mix(s.colour, vec3(0.30f, 0.23f, 0.16f), 0.75f * (1.0f - Step(0.02f, 0.09f, 6.5f * c.border)));
            const float streak = Step(0.42f, 0.66f, Noise(vec3(p.z * 0.55f, p.y * 0.03f, p.x * 0.2f), 303) * (0.55f + 0.7f * Fbm(p * 0.05f, 3, 304)));
            s.colour = glm::mix(s.colour, vec3(0.44f, 0.27f, 0.12f), 0.80f * streak);
            s.roughness += 0.25f * streak;
        }
        m.Bleed(0.55f, 305);
        break;
    case 47: {
        k = {Gloss({0.56f, 0.62f, 0.54f}, 0.14f), Paint({0.27f, 0.30f, 0.26f}, 0.7f), {{0.30f, 0.18f, 0.11f}, 0.5f, 0.6f, 0.06f, Tone::Copper}, Paint({0.20f, 0.21f, 0.185f}, 0.8f)};
        k.wear = 0.25f;
        k.grime = 0.9f;
        k.grain = 0.3f;
        m.Base(k);
        if (!shown && t.zone != Zone::Forend) break;
        constexpr float kTile = 7.2f;
        const vec2 cell = glm::floor(q / kTile), f = glm::abs(glm::fract(q / kTile) - 0.5f) * kTile;
        const int x = static_cast<int>(cell.x), y = static_cast<int>(cell.y);
        const float in = 0.5f * kTile - std::max(f.x, f.y);
        const float tone = Rand(x, y, 0, 310);
        const bool gone = tone > 0.93f;
        s.colour *= 0.84f + 0.24f * tone;
        if (tone > 0.62f && !gone) {
            const vec2 c = q + 0.8f * vec2(Noise(p * 0.7f, 311), Noise(p * 0.7f, 312)) - (cell + 0.5f) * kTile;
            const float a = Rand(x, y, 1, 310) * kTau;
            const float open = 1.0f - Step(0.04f, 0.11f, std::abs(c.x * std::cos(a) + c.y * std::sin(a)));
            s.colour *= 1.0f - 0.75f * open;
            s.height -= 0.10f * open;
        }
        const float grout = gone ? 1.0f : 1.0f - Step(0.22f, 0.40f, in);
        m.Lay(Paint(vec3(0.17f, 0.155f, 0.125f) * (0.5f + 0.9f * Fbm(p * 0.6f, 3, 313)), 0.95f, 0.06f), grout);
        s.height -= (gone ? 0.32f : 0.26f) * grout;
        const float mould = Fbm(p * 0.055f, 4, 314) + 0.08f * (1.0f - Step(0.3f, 1.6f, in));
        s.colour = glm::mix(s.colour, vec3(0.13f, 0.13f, 0.085f), 0.7f * Step(0.54f, 0.68f, mould));
        s.colour = glm::mix(s.colour, vec3(0.36f, 0.19f, 0.09f), 0.55f * Step(0.68f, 0.86f, Noise(vec3(p.z * 0.6f, p.y * 0.035f, 0.0f), 315)));
        break;
    }
    case 48: {
        const Mat old{{0.40f, 0.28f, 0.12f}, 0.95f, 0.34f, 0.30f, Tone::Brass};
        k = {old, old, kBrass, Stained({0.19f, 0.115f, 0.065f}, 0.4f)};
        k.wood = true;
        k.bare = kBrass;
        k.wear = 0.8f;
        k.grime = 0.95f;
        m.Base(k);
        if (m.Metal()) s.colour *= 0.60f + 0.75f * Fbm(p * 0.11f, 4, 320);
        if (!shown) break;
        const float panel = m.Panel(1.9f);
        const vec2 c = vec2(q.x, q.y - (t.zone == Zone::Barrel ? 0.0f : t.panel.centre.y)) / 5.6f;
        const vec2 cell = glm::floor(c), f = (glm::fract(c) - 0.5f) * 5.6f;
        const bool star = ((static_cast<int>(cell.x) + static_cast<int>(cell.y)) & 1) == 0;
        const float shape = glm::length(f) - (star ? 1.25f + 0.60f * std::cos(4.0f * std::atan2(f.y, f.x)) : 0.62f);
        const float hole = panel * (1.0f - Step(-0.08f, 0.06f, shape)), rim = panel * (1.0f - Step(0.12f, 0.26f, std::abs(shape - 0.22f)));
        m.Lay(kBrass, rim);
        m.Lay(Paint({0.92f, 0.62f, 0.24f}, 0.8f, 0.1f), hole);
        m.Glow(0.45f * hole, 0.1f * cell.x + 0.23f * cell.y);
        const float line = m.Inset(1.3f, 0.26f);
        s.colour *= 1.0f - 0.6f * line;
        s.height += 0.05f * rim - 0.30f * hole - 0.06f * line;
        break;
    }
    case 49: {
        k = {Paint({0.47f, 0.345f, 0.215f}, 0.94f, 0.07f), Paint({0.40f, 0.29f, 0.18f}, 0.94f, 0.07f), kBlack, Paint({0.33f, 0.235f, 0.145f}, 0.94f, 0.07f)};
        k.wear = 0.0f;
        k.shade = 0.5f;
        k.grime = 0.7f;
        m.Base(k);
        if (t.zone == Zone::Small) break;
        float crease = 0.0f, lit = 0.0f;
        for (const float size : {26.0f, 11.0f, 5.5f}) {
            const Cells c = Worley(q / size + 0.8f * vec2(Fbm(q * 0.09f, 3, 330), Fbm(q * 0.09f + 3.0f, 3, 331)), 332 + static_cast<uint32_t>(size), 0.95f);
            const float a = c.id * kTau * 7.0f;
            s.height += size * 0.05f * (c.offset.x * std::cos(a) + c.offset.y * std::sin(a));
            crease = std::max(crease, 1.0f - Step(0.05f, 0.45f, size * c.border));
            lit += 0.5f * std::cos(a + 0.7f);
        }
        s.colour *= 1.0f + 0.11f * lit;
        s.colour = glm::mix(s.colour, vec3(0.58f, 0.45f, 0.30f), 0.14f * crease);
        s.colour *= 0.88f + 0.24f * Noise(vec3(q.x * 0.7f, q.y * 5.0f, 0.0f), 334);
        s.colour *= 1.0f - 0.34f * Step(0.56f, 0.62f, Fbm(p * 0.045f, 3, 335));
        if (t.zone == Zone::Slide && t.side > 0.75f) {
            const vec2 d = m.Reading();
            const vec2 e(std::abs(d.x) - std::max(5.5f, t.panel.half.y * 0.75f), d.y - 0.10f * t.panel.half.y);
            const float r = t.panel.half.y * 0.34f * (0.90f + 0.25f * Noise(vec3(std::atan2(e.y, e.x) * 2.5f, d.x > 0.0f ? 1.0f : 0.0f, 0.0f), 336));
            const float hole = 1.0f - Step(r - 0.10f, r + 0.10f, glm::length(e));
            m.Lay(Paint({0.68f, 0.56f, 0.39f}, 0.9f, 0.1f), 1.0f - Step(r + 0.25f, r + 0.45f, glm::length(e)));
            m.Lay(Paint({0.022f, 0.018f, 0.016f}, 0.95f, 0.05f), hole);
            s.height -= 0.35f * hole;
        }
        break;
    }
    case 50: {
        k = {{{0.72f, 0.65f, 0.50f}, 0.45f, 0.44f, 0.06f, Tone::Clear}, {{0.60f, 0.52f, 0.38f}, 0.40f, 0.50f, 0.05f, Tone::Clear}, kDarkSteel,
             {{0.62f, 0.54f, 0.40f}, 0.45f, 0.44f, 0.06f, Tone::Clear}};
        k.bare = {{0.80f, 0.74f, 0.60f}, 0.5f, 0.35f, 0.08f, Tone::Clear};
        k.wear = 0.45f;
        k.grime = 1.0f;
        m.Base(k);
        if (t.zone == Zone::Small) break;
        float hollow = 0.0f;
        if (shown) {
            const float ridge = std::pow(std::abs(std::sin((p.z / 11.0f + 0.04f * std::sin(p.y * 0.5f)) * kTau * 0.5f)), 0.45f);
            hollow = 1.0f - ridge;
            s.height += 0.85f * ridge;
        }
        m.IvoryGrain(0.18f);
        const Cells c = Worley(q / 1.5f, 340);
        const float porous = Step(0.50f, 0.66f, Fbm(p * 0.075f, 3, 341));
        const float pore = c.id > 0.3f ? porous * (1.0f - Step(0.14f, 0.24f, c.near)) : 0.0f;
        s.height -= 0.12f * pore;
        s.colour *= 1.0f - 0.72f * pore;
        s.colour *= 1.0f - 0.6f * (1.0f - Step(0.003f, 0.011f, std::abs(Noise(vec3(p.x * 0.35f, p.y * 0.35f, p.z * 0.03f), 342) - 0.5f)));
        s.colour = glm::mix(s.colour, vec3(0.27f, 0.175f, 0.095f), 0.72f * Clamp01(hollow * 1.15f + 0.35f * porous - 0.1f));
        break;
    }
    case 52: {
        const Mat dark{{0.090f, 0.095f, 0.115f}, 1.00f, 0.17f, 0.32f, Tone::Blued};
        k = {dark, dark, kNickel, Gloss({0.095f, 0.090f, 0.092f}, 0.26f)};
        k.wear = 0.22f;
        k.shade = 0.4f;
        k.grain = 0.3f;
        m.Base(k);
        if (m.Showpiece()) m.Lay(kNickel, m.Inset(1.2f, 0.26f));
        const bool cut = t.zone != Zone::Barrel || std::abs(p.z - t.panel.centre.x) > t.panel.half.x - 45.0f;
        if (shown && cut) m.Carve(Scrollwork(), m.Panel(2.3f), kNickel, Paint({0.060f, 0.060f, 0.068f}, 0.5f, 0.5f), 0.12f);
        break;
    }
    case 53: {
        const Mat red = Paint({0.70f, 0.055f, 0.040f}, 0.45f, 0.45f), white = Paint({0.90f, 0.88f, 0.82f}, 0.5f);
        k = {Paint({0.115f, 0.115f, 0.120f}, 0.6f, 0.4f), Paint({0.13f, 0.13f, 0.135f}, 0.6f, 0.4f), red, Paint({0.12f, 0.12f, 0.125f}, 0.84f)};
        k.wear = 0.55f;
        k.grime = 0.6f;
        m.Base(k);
        const float half = std::min(26.0f, t.panel.half.x * 0.62f), along = std::abs(p.z - t.panel.centre.x);
        bool stripe = false;
        m.ahead = 0.40f * t.panel.half.x;
        if (m.Band(half + 7.0f, stripe)) {
            m.Lay(red, 1.0f);
            if (along > half + 0.5f && !stripe) m.Lay(Paint({0.07f, 0.07f, 0.075f}, 0.5f), 1.0f);
            if (along > half - 0.4f && along < half + 0.5f) m.Lay(white, 1.0f);
        }
        const float size = std::min(5.6f, 2.0f * half * 6.0f / (7.0f * 5.4f) * 0.92f);
        m.Badge("WARNING", size, white, size * 0.17f, 0.0f);
        if (t.zone == Zone::Barrel && Fract((p.z + 4.0f) / 90.0f) < 0.10f) m.Lay(red, 1.0f);
        m.Scores(0.30f, kDarkSteel);
        break;
    }
    default: m.Base(k); break;
    }
    return m.Finish();
}

FinishSample Mythic(int id, Maker m) {
    const FinishTexel& t = m.t;
    FinishSample& s = m.s;
    const vec3& p = t.p;
    const vec2& q = t.q;
    const bool shown = m.Showpiece() || t.zone == Zone::Barrel;
    const bool wide = m.Large() || t.zone == Zone::Forend;
    const bool face = t.zone == Zone::Slide && t.side > 0.8f;
    Parts k;
    switch (id) {
    case 54: {
        k = {Gloss({0.030f, 0.032f, 0.038f}, 0.08f), Paint({0.090f, 0.090f, 0.098f}, 0.5f, 0.5f), kChrome, Gloss({0.055f, 0.045f, 0.048f}, 0.2f)};
        k.wear = 0.05f;
        k.shade = 0.3f;
        k.grain = 0.1f;
        m.Base(k);
        if (m.Large()) m.Glow(0.75f * m.Inset(1.3f, 0.24f), 0.2f + p.z * 0.004f);
        if (!shown && t.zone != Zone::Forend) break;
        const float at = q.y / 0.62f;
        const int row = static_cast<int>(std::floor(at));
        const float line = Step(0.10f, 0.30f, Fract(at)) * (1.0f - Step(0.62f, 0.82f, Fract(at)));
        const float snow = Rand(static_cast<int>(std::floor(q.x / 0.9f)), row, 0, 350), phase = Rand(row, 1, 0, 350);
        m.Glow(line * (snow > 0.90f ? 0.80f : 0.050f + 0.110f * snow) * Step(0.7f, 1.0f, t.edge), phase);
        if (!face) break;
        vec2 d = m.Reading();
        d.x += std::abs(d.y - 1.6f) < 1.0f ? 1.3f : std::abs(d.y + 2.4f) < 0.7f ? -0.8f : 0.0f;
        const float size = std::min(t.panel.half.y * 1.05f, 2.0f * t.panel.half.x * 0.85f / 5.4f);
        const float ink = Text(d, "204863", size);
        m.Glow((1.0f - Step(size * 0.075f - 0.05f, size * 0.075f + 0.06f, ink)) * (0.35f + 0.65f * line), phase);
        m.Glow(0.16f * (1.0f - Step(0.0f, 1.6f, ink)) * line, 0.5f);
        break;
    }
    case 55: {
        k = {Paint({0.060f, 0.060f, 0.070f}, 0.34f, 0.8f), kBlack, kGold, Paint({0.085f, 0.080f, 0.078f}, 0.7f)};
        k.bare = kGold;
        k.wear = 0.10f;
        k.shade = 0.35f;
        m.Base(k);
        if (m.Large()) {
            const Cells c = Worley(q / 3.4f, 360);
            const float star = c.id > 0.60f ? 1.0f - Step(0.04f, 0.10f, c.near) : 0.0f;
            m.Lay(kGold, star);
            m.Glow(0.70f * star, c.id * 5.0f);
            const float rim = m.Inset(1.2f, 0.26f);
            m.Lay(kGold, rim);
            m.Glow(0.55f * rim, p.z * 0.005f);
        }
        if (face) {
            const vec2 d = m.Reading();
            const float r = t.panel.half.y * 0.58f, l = glm::length(d), a = std::atan2(d.y, d.x);
            const float ray = 0.45f + 0.95f * Fbm(vec2(std::cos(a), std::sin(a)) * 3.4f, 4, 361) + 0.55f * std::pow(std::abs(std::cos(a)), 6.0f);
            const float corona = std::exp(-std::max(0.0f, l - r) / (r * 0.38f * ray * ray)) * Step(r - 0.15f, r + 0.05f, l);
            s.glow *= Step(r, r * 1.4f, l);
            m.Lay(Gloss({0.010f, 0.010f, 0.012f}, 0.08f), 1.0f - Step(r - 0.05f, r + 0.05f, l));
            m.Glow(corona * (1.0f - 0.45f * Step(0.0f, 1.2f, l - r)), l * 0.03f);
        }
        break;
    }
    case 56: {
        k = {Gloss({0.085f, 0.030f, 0.036f}, 0.24f), Gloss({0.060f, 0.026f, 0.030f}, 0.28f), kBlackGloss, Gloss({0.080f, 0.026f, 0.032f}, 0.3f)};
        k.wear = 0.0f;
        k.shade = 0.5f;
        m.Base(k);
        if (t.zone == Zone::Small) break;
        const vec3 w = vec3(p.x, p.y, p.z * 0.62f) * 0.075f;
        const vec3 bent = w + 0.55f * vec3(Fbm(w * 2.0f, 2, 370), Fbm(w * 2.0f + 3.0f, 2, 371), Fbm(w * 2.0f + 6.0f, 2, 372));
        const float big = std::abs(Noise(bent, 373) - 0.5f), small = std::abs(Noise(bent * 2.7f, 374) - 0.5f);
        const float vein = std::max(1.0f - Step(0.010f, 0.034f, big), 0.60f * (1.0f - Step(0.010f, 0.040f, small)) * (1.0f - Step(0.10f, 0.26f, big)));
        s.colour = glm::mix(s.colour, vec3(0.30f, 0.020f, 0.030f), std::min(1.0f, 0.8f * vein + 0.25f * (1.0f - Step(0.0f, 0.16f, big))));
        s.height += 0.26f * std::max(1.0f - Step(0.0f, 0.06f, big), 0.4f * (1.0f - Step(0.0f, 0.06f, small)));
        m.Glow(0.90f * vein * vein, (p.z + 80.0f) * 0.0042f - p.y * 0.002f);
        break;
    }
    case 57: {
        k = {{{0.105f, 0.060f, 0.250f}, 1.0f, 0.20f, 0.34f, Tone::Violet}, {{0.060f, 0.050f, 0.125f}, 0.9f, 0.30f, 0.2f, Tone::Violet},
             {{0.10f, 0.42f, 0.55f}, 1.0f, 0.18f, 0.3f, Tone::Blue}, Paint({0.075f, 0.070f, 0.110f}, 0.7f)};
        k.wear = 0.0f;
        k.shade = 0.4f;
        m.Base(k);
        if (!wide) break;
        const auto land = [](const vec3& at) { return Fbm(at * 0.038f, 3, 380) * 13.0f; };
        const float height = land(p);
        const vec3 rise(land(p + vec3(0.5f, 0.0f, 0.0f)) - height, land(p + vec3(0.0f, 0.5f, 0.0f)) - height, land(p + vec3(0.0f, 0.0f, 0.5f)) - height);
        const float away = std::min(Fract(height), 1.0f - Fract(height)) / std::max(0.02f, 2.0f * glm::length(rise));
        const bool heavy = static_cast<int>(std::floor(height + 0.5f)) % 4 == 0;
        m.Glow(heavy ? 0.95f * (1.0f - Step(0.17f, 0.27f, away)) : 0.42f * (1.0f - Step(0.07f, 0.16f, away)), height * 0.09f);
        s.colour = glm::mix(s.colour, vec3(0.10f, 0.35f, 0.62f), 0.25f * Clamp01(height / 13.0f));
        break;
    }
    case 58: {
        k = {Paint({0.115f, 0.100f, 0.095f}, 0.88f, 0.22f), Paint({0.095f, 0.085f, 0.082f}, 0.88f, 0.22f), kBlack, Paint({0.095f, 0.080f, 0.074f}, 0.9f)};
        k.wear = 0.0f;
        k.shade = 0.5f;
        m.Base(k);
        if (!wide) break;
        const Cells c = Worley((q + 2.2f * vec2(Fbm(q * 0.16f, 3, 390), Fbm(q * 0.16f + 5.0f, 3, 391))) / 9.5f, 392, 0.95f);
        const float gap = 9.5f * c.border, heat = Step(0.30f, 0.62f, Fbm(p * 0.032f, 3, 393)), width = 0.16f + 0.75f * heat;
        const float melt = 1.0f - Step(width * 0.35f, width, gap), rock = Fbm(p * 0.8f, 4, 394);
        s.height += 0.55f * Step(0.0f, 1.9f, gap) + 0.22f * rock;
        s.colour *= 0.55f + 0.85f * rock;
        s.colour = glm::mix(s.colour, vec3(0.34f, 0.055f, 0.015f), 0.8f * heat * (1.0f - Step(0.0f, width * 2.4f, gap)));
        m.Lay(Paint({0.85f, 0.30f, 0.04f}, 0.9f, 0.1f), melt);
        m.Glow(std::max(melt * (0.55f + 0.45f * heat), 0.16f * heat * (1.0f - Step(0.0f, width * 3.4f, gap))), gap * 0.35f + Fbm(p * 0.05f, 2, 395));
        break;
    }
    case 59: {
        k = {kChrome, kBlackGloss, kChrome, Gloss({0.085f, 0.080f, 0.100f}, 0.14f)};
        k.wear = 0.0f;
        k.shade = 0.35f;
        k.grain = 0.1f;
        m.Base(k);
        if (!shown) break;
        const float at = p.z * 0.0085f + 0.30f * t.n.y + 0.16f * t.n.x + 0.55f * Fbm(p * 0.018f, 3, 400);
        const vec3 hue = 0.5f + 0.5f * glm::cos(kTau * (vec3(at) + vec3(0.02f, 0.34f, 0.66f)));
        s.colour = glm::mix(vec3(0.42f), hue, 0.62f) * 0.86f;
        s.tone = Tone::Steel;
        m.Glow(0.8f * m.Inset(1.4f, 0.24f), p.z * 0.006f + p.y * 0.004f);
        break;
    }
    case 60: {
        const Mat yellow = Paint({0.80f, 0.64f, 0.06f}, 0.45f, 0.4f);
        k = {Paint({0.215f, 0.225f, 0.215f}, 0.55f, 0.5f), Paint({0.150f, 0.158f, 0.150f}, 0.6f, 0.45f), yellow, Paint({0.115f, 0.122f, 0.112f}, 0.84f)};
        k.wear = 0.55f;
        k.grime = 0.7f;
        m.Base(k);
        m.Scores(0.22f, kDarkSteel);
        if (m.Large()) {
            const float seep = 1.0f - Step(0.12f, 0.75f + 0.8f * Fbm(p * 0.12f, 3, 410), t.cave);
            const float drip = t.side > 0.5f ? Step(0.76f, 0.80f, Noise(vec3(p.z * 0.45f, p.y * 0.025f, p.x * 0.3f), 411)) * Step(0.44f, 0.56f, Fbm(p * 0.05f, 2, 412)) : 0.0f;
            const float wet = std::max(0.85f * seep, 0.9f * drip);
            m.Lay(Gloss({0.24f, 0.55f, 0.10f}, 0.1f), wet);
            s.height += 0.05f * drip;
            m.Glow(0.85f * wet, p.y * 0.03f + p.z * 0.004f);
        }
        if (!face) break;
        const vec2 d = m.Reading();
        const float l = glm::length(d) / (t.panel.half.y * 0.66f);
        if (l > 1.12f) break;
        const float a = Fract((std::atan2(d.y, d.x) / kTau + 0.25f) * 3.0f + 0.5f);
        m.Lay(l > 1.02f || l < 0.17f || (l > 0.27f && l < 0.88f && a > 0.25f && a < 0.75f) ? Paint({0.045f, 0.045f, 0.045f}, 0.5f) : yellow, 1.0f);
        s.glow = 0.0f;
        break;
    }
    case 61: {
        k = {Gloss({0.030f, 0.050f, 0.165f}, 0.09f), kGold, kGold, Gloss({0.035f, 0.045f, 0.115f}, 0.12f)};
        k.wear = 0.0f;
        k.shade = 0.3f;
        k.grain = 0.1f;
        m.Base(k);
        if (!shown && t.zone != Zone::Forend) break;
        const float cloud = Fbm(p * 0.035f, 5, 420);
        s.colour = glm::mix(s.colour, vec3(0.13f, 0.12f, 0.36f), Step(0.48f, 0.70f, cloud));
        if (cloud > 0.45f) m.Lay(Paint({0.85f, 0.85f, 0.90f}, 0.5f), 0.7f * (1.0f - Step(0.03f, 0.08f, Worley(q / 2.1f, 421).near)));
        constexpr float kSky = 11.0f;
        const vec2 at = q / kSky;
        const int x = static_cast<int>(std::floor(at.x)), y = static_cast<int>(std::floor(at.y));
        const auto star = [](int i, int j) { return vec2(static_cast<float>(i) + 0.15f + 0.7f * Rand(i, j, 0, 422), static_cast<float>(j) + 0.15f + 0.7f * Rand(i, j, 1, 422)); };
        float lines = 9.0f, stars = 9.0f, which = 0.0f;
        for (int j = y - 1; j <= y + 1; ++j) {
            for (int i = x - 1; i <= x + 1; ++i) {
                const vec2 a = star(i, j);
                if (Rand(i, j, 2, 422) < 0.55f) lines = std::min(lines, Segment(at, a, star(i + 1, j)));
                if (Rand(i, j, 3, 422) < 0.35f) lines = std::min(lines, Segment(at, a, star(i, j + 1)));
                const vec2 d = glm::sqrt(glm::abs(at - a) * kSky);
                const float reach = (d.x + d.y) * (d.x + d.y) / (0.55f + 0.75f * Rand(i, j, 4, 422));
                if (reach < stars) {
                    stars = reach;
                    which = Rand(i, j, 5, 422);
                }
            }
        }
        const float line = 1.0f - Step(0.06f, 0.13f, lines * kSky), lit = 1.0f - Step(0.75f, 1.15f, stars);
        m.Lay(kGold, std::max(line, lit));
        m.Glow(std::max(0.95f * lit, 0.22f * line), which);
        if (t.zone == Zone::Slide) m.Lay(kGold, m.Inset(0.9f, 0.55f));
        break;
    }
    case 62: {
        const Mat red{{0.34f, 0.060f, 0.055f}, 1.0f, 0.20f, 0.3f, Tone::Red}, black{{0.060f, 0.035f, 0.040f}, 0.90f, 0.24f, 0.25f, Tone::Steel};
        k = {red, kBlack, kChrome, Gloss({0.075f, 0.050f, 0.055f}, 0.22f)};
        k.wear = 0.06f;
        k.shade = 0.45f;
        m.Base(k);
        if (!shown) break;
        int layer = 0;
        const float in = Layers(p, 1.8f, 1.15f, layer);
        const float width = 0.34f + 0.30f * Rand(layer, 0, 0, 180);
        const float lit = Step(0.0f, 0.10f, in) * (1.0f - Step(width, width + 0.10f, in));
        m.Lay(black, 1.0f);
        m.Lay(red, lit);
        s.height += 0.035f * lit;
        if (Rand(layer, 1, 0, 180) > 0.48f) m.Glow(0.85f * lit, p.z * 0.006f + 0.1f * static_cast<float>(layer));
        if (!face) break;
        const float r = t.panel.half.y * 0.70f;
        const vec2 d = m.Reading();
        const float l = glm::length(d);
        if (l < r) {
            const float seas = Step(0.40f, 0.62f, Fbm(vec3(d / r * 1.7f, 4.0f), 4, 182));
            m.Lay({glm::mix(vec3(0.72f, 0.30f, 0.22f), vec3(0.32f, 0.075f, 0.060f), seas), 0.5f, 0.4f, 0.1f, Tone::Red}, 1.0f);
            s.glow = 0.0f;
            m.Glow(0.55f * (1.0f - 0.75f * seas) * Step(-0.9f, 0.5f, (d.x + d.y) / r), 0.3f);
        }
        m.Lay(kChrome, 1.0f - Step(0.16f, 0.26f, std::abs(l - r - 0.2f)));
        break;
    }
    case 63: {
        k = {Gloss({0.82f, 0.80f, 0.76f}, 0.12f), kGold, kGold, kIvory};
        k.wear = 0.0f;
        k.shade = 0.4f;
        k.grain = 0.15f;
        m.Base(k);
        if (shown || !m.Metal()) m.Pearl();
        if (!shown) break;
        s.colour *= glm::mix(vec3(1.0f), vec3(1.0f, 0.80f, 0.66f), 0.75f * (1.0f - t.along));
        const float h = Scrollwork().At(q);
        const float leaf = m.Panel(1.9f) * Step(0.12f, 0.45f, h), line = m.Inset(1.1f, 0.34f);
        m.Lay(kGold, std::max(leaf, line));
        s.height += 0.10f * leaf * h;
        m.Glow(std::max(0.55f * leaf * Step(0.45f, 0.95f, h), 0.50f * line), p.z * 0.0035f + 0.02f * p.y);
        break;
    }
    default: m.Base(k); break;
    }
    return m.Finish();
}

}

FinishSample EvalFinish(int skin_id, const FinishTexel& t) {
    const Maker m(t);
    if (skin_id == 38 || skin_id == 51) return Verdigris(skin_id == 51, m);
    if (skin_id < 12) return Factory(skin_id, m);
    if (skin_id < 26) return Tactical(skin_id, m);
    if (skin_id < 40) return Artisan(skin_id, m);
    if (skin_id < 54) return Horror(skin_id, m);
    return Mythic(skin_id, m);
}

}
