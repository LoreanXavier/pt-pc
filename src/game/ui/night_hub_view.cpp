#include "game/ui/night_hub_view.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include "engine/audio/audio_engine.h"
#include "engine/render/texture_manager.h"
#include "engine/ui/text_layout.h"
#include "game/game.h"
#include "game/ui/dialog_view.h"
#include "game/ui/options_menu.h"
#include "game/ui/prompt_hint.h"
#include "game/ui/ui_assets.h"

namespace pt::game {

namespace {

constexpr const char* kCursorSound = "Play_sys_cursor_01";
constexpr const char* kSelectSound = "Play_sys_change_01";
constexpr const char* kCancelSound = "Play_sys_cursor_01";

constexpr float kLeftX0 = 76.0f;
constexpr float kLeftX1 = 532.0f;
constexpr float kDividerX = 580.0f;
constexpr float kRightX0 = 626.0f;
constexpr float kRightX1 = 1204.0f;
constexpr float kHeaderY0 = 32.0f;
constexpr float kHeaderY1 = 78.0f;
constexpr float kHeaderLineY = 86.0f;
constexpr float kListTopY = 112.0f;
constexpr float kFooterLineY = 648.0f;

struct PlacedRow {
    int flat_index = 0;
    const NightHubItem* item = nullptr;
    float y0 = 0.0f;
    float y1 = 0.0f;
};

struct PlacedSection {
    std::string title_key;
    float y0 = 0.0f;
    float line_y = 0.0f;
};

struct HubLayout {
    std::vector<PlacedSection> sections;
    std::vector<PlacedRow> rows;
};

HubLayout BuildLayout(const NightHubSnapshot& data) {
    HubLayout out;
    int total_items = 0;
    for (const auto& s : data.sections) total_items += static_cast<int>(s.items.size());
    const bool dense = total_items >= 10;
    const float sec_h = dense ? 24.0f : 28.0f;
    const float row_h = dense ? 34.0f : 40.0f;
    const float row_gap = dense ? 2.0f : 4.0f;
    const float sec_gap = dense ? 14.0f : 22.0f;

    float y = kListTopY;
    int flat = 0;
    for (size_t si = 0; si < data.sections.size(); ++si) {
        const auto& sec = data.sections[si];
        if (sec.items.empty()) continue;
        if (si > 0) y += sec_gap;
        out.sections.push_back({sec.title_key, y, y + sec_h});
        y += sec_h + (dense ? 6.0f : 10.0f);
        for (const auto& item : sec.items) {
            out.rows.push_back({flat++, &item, y, y + row_h});
            y += row_h + row_gap;
        }
    }
    return out;
}

glm::vec2 PointerToCanvas(glm::vec2 uif) {
    return {(uif.x + 64.0f) * 10.0f, (36.0f - uif.y) * 10.0f};
}

bool InRect(glm::vec2 p, float x0, float y0, float x1, float y1) {
    return p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1;
}

void DrawSolid(ui::UiBatch& batch, const UiCanvas& canvas, float x0, float y0, float x1, float y1, glm::vec4 color) {
    if (color.a <= 0.001f) return;
    batch.Quad(canvas.ToTarget({x0, y0}), canvas.ToTarget({x1, y1}), {0.0f, 0.0f}, {1.0f, 1.0f}, color,
               ui::UiDrawParams::Plain(TextureManager::kWhite), ui::UiShade::Solid, ui::UiBlend::Alpha);
}

void DrawHGrad(ui::UiBatch& batch, const UiCanvas& canvas, float x0, float x1, float y0, float y1, glm::vec4 cl, glm::vec4 cr) {
    if (cl.a <= 0.001f && cr.a <= 0.001f) return;
    const ui::UiDrawParams plain = ui::UiDrawParams::Plain(TextureManager::kWhite);
    const std::vector<ui::UiVertex> v = {
        {canvas.ToTarget({x0, y0}), {0, 0}, cl}, {canvas.ToTarget({x1, y0}), {0, 0}, cr}, {canvas.ToTarget({x1, y1}), {0, 0}, cr},
        {canvas.ToTarget({x0, y0}), {0, 0}, cl}, {canvas.ToTarget({x1, y1}), {0, 0}, cr}, {canvas.ToTarget({x0, y1}), {0, 0}, cl},
    };
    batch.Draw(v, plain, ui::UiShade::Solid, ui::UiBlend::Alpha);
}

void DrawVGrad(ui::UiBatch& batch, const UiCanvas& canvas, float x0, float x1, float y0, float y1, glm::vec4 ct, glm::vec4 cb) {
    if (ct.a <= 0.001f && cb.a <= 0.001f) return;
    const ui::UiDrawParams plain = ui::UiDrawParams::Plain(TextureManager::kWhite);
    const std::vector<ui::UiVertex> v = {
        {canvas.ToTarget({x0, y0}), {0, 0}, ct}, {canvas.ToTarget({x1, y0}), {0, 0}, ct}, {canvas.ToTarget({x1, y1}), {0, 0}, cb},
        {canvas.ToTarget({x0, y0}), {0, 0}, ct}, {canvas.ToTarget({x1, y1}), {0, 0}, cb}, {canvas.ToTarget({x0, y1}), {0, 0}, cb},
    };
    batch.Draw(v, plain, ui::UiShade::Solid, ui::UiBlend::Alpha);
}

void DrawPtGlowBar(ui::UiBatch& batch, const UiCanvas& canvas, float x0, float y0, float x1, float y1, float peak_alpha) {
    if (peak_alpha <= 0.001f) return;
    const float w = x1 - x0;
    const float a = x0 + w * 0.20f;
    const float b = x1 - w * 0.20f;
    DrawHGrad(batch, canvas, x0, a, y0, y1, {1.0f, 1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 1.0f, peak_alpha});
    DrawHGrad(batch, canvas, a, b, y0, y1, {1.0f, 1.0f, 1.0f, peak_alpha}, {1.0f, 1.0f, 1.0f, peak_alpha});
    DrawHGrad(batch, canvas, b, x1, y0, y1, {1.0f, 1.0f, 1.0f, peak_alpha}, {1.0f, 1.0f, 1.0f, 0.0f});
}

void DrawPtHairline(ui::UiBatch& batch, const UiCanvas& canvas, float x0, float x1, float y, float alpha) {
    DrawHGrad(batch, canvas, x0, x1, y, y + 1.0f, {1.0f, 1.0f, 1.0f, alpha}, {1.0f, 1.0f, 1.0f, 0.0f});
}

constexpr uint32_t kStreetWidth = 960, kStreetHeight = 540;
constexpr glm::vec2 kVanish{904.0f, 300.0f};
constexpr float kFocal = 620.0f, kEye = 1.6f, kHouses = 10.5f, kKerb = 6.8f;

float Hash(int a, int b, int c = 0) {
    uint32_t h = static_cast<uint32_t>(a) * 374761393u + static_cast<uint32_t>(b) * 668265263u + static_cast<uint32_t>(c) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}

float Soft(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float SmoothNoise(float x, float y, int seed) {
    const float fx = std::floor(x), fy = std::floor(y);
    const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
    const float u = Soft(0.0f, 1.0f, x - fx), v = Soft(0.0f, 1.0f, y - fy);
    return std::lerp(std::lerp(Hash(ix, iy, seed), Hash(ix + 1, iy, seed), u), std::lerp(Hash(ix, iy + 1, seed), Hash(ix + 1, iy + 1, seed), u), v);
}

float StreetLight(float cx, float cy) {
    const float dx = (cx - kVanish.x) / kFocal, dy = (cy - kVanish.y) / kFocal;
    const int side = dx < 0.0f ? 0 : 1;
    const float wall_z = kHouses / std::max(std::abs(dx), 1.0e-4f);
    const auto haze = [](float z) { return 0.21f * (1.0f - std::exp(-z / 48.0f)) * (0.55f + 0.45f * std::exp(-std::max(z - 60.0f, 0.0f) / 160.0f)); };
    if (dy > 0.0f && kEye / dy < wall_z) {
        const float z = kEye / dy, x = dx * z;
        const bool road = std::abs(x) < kKerb;
        const float wet = SmoothNoise(x * 0.55f, z * 0.16f, 3) * 0.6f + SmoothNoise(x * 2.1f, z * 0.5f, 4) * 0.4f;
        float l = road ? 0.020f + 0.050f * Soft(0.45f, 0.8f, wet) : 0.042f + 0.02f * wet;
        if (!road && std::abs(x) - kKerb < 0.25f) l *= 1.6f;
        if (road && std::abs(std::abs(x) - 0.14f) < 0.06f) l += 0.035f * Soft(0.3f, 0.6f, SmoothNoise(z * 0.7f, 2.0f, 6));
        return l * std::exp(-z / 40.0f) + haze(z) * 0.62f;
    }
    float at = 4.0f;
    int house = 0;
    while (at + 8.0f + 5.0f * Hash(house, side, 1) < wall_z && house < 64) at += 8.0f + 5.0f * Hash(house++, side, 1);
    const float width = 8.0f + 5.0f * Hash(house, side, 1), along = (wall_z - at) / width;
    const float top = 9.5f + 3.2f * std::floor(4.0f * Hash(house, side, 2));
    const float h = kEye - dy * wall_z;
    const float glow = 0.10f * std::exp(-std::max(-dy, 0.0f) * 3.6f) + 0.035f * std::exp(-std::max(-dy, 0.0f) * 1.1f);
    if (h > top || wall_z > 420.0f) return glow + 0.02f * SmoothNoise(cx * 0.006f, cy * 0.012f, 9);
    float l = 0.030f + 0.018f * Hash(house, side, 3);
    if (h > top - 0.55f) l *= 1.9f;
    const int columns = 3 + static_cast<int>(2.0f * Hash(house, side, 4));
    const float column = along * static_cast<float>(columns), floor = (h - 4.0f) / 3.2f;
    const float u = column - std::floor(column), v = floor - std::floor(floor);
    if (h < 3.6f) {
        l *= u > 0.14f && u < 0.86f && h < 2.9f ? 0.45f : 1.25f;
    } else if (floor >= 0.0f && u > 0.30f && u < 0.70f && v > 0.18f && v < 0.74f) {
        const bool lit = Hash(static_cast<int>(column) + house * 8, static_cast<int>(floor), 20 + side) > 0.955f;
        l = lit ? 0.42f : 0.012f;
        if (std::abs(u - 0.5f) < 0.02f || std::abs(v - 0.46f) < 0.02f) l *= 0.4f;
    } else if (floor >= 0.0f && u > 0.27f && u < 0.73f && v > 0.13f && v < 0.18f) {
        l *= 1.7f;
    }
    l *= 0.75f + 0.25f * Soft(0.0f, 0.04f, std::min(along, 1.0f - along));
    return std::lerp(l * std::exp(-wall_z / 60.0f), 0.0f, 0.0f) + haze(wall_z) * (0.55f + 0.45f * std::exp(-h / 14.0f));
}

std::vector<uint8_t> PaintStreet() {
    std::vector<uint8_t> out(static_cast<size_t>(kStreetWidth) * kStreetHeight * 4u);
    for (uint32_t y = 0; y < kStreetHeight; ++y) {
        for (uint32_t x = 0; x < kStreetWidth; ++x) {
            float l = 0.0f;
            for (int s = 0; s < 4; ++s) {
                const float cx = (static_cast<float>(x) + 0.25f + 0.5f * static_cast<float>(s & 1)) * UiCanvas::kWidth / kStreetWidth;
                const float cy = (static_cast<float>(y) + 0.25f + 0.5f * static_cast<float>(s >> 1)) * UiCanvas::kHeight / kStreetHeight;
                l += 0.25f * StreetLight(cx, cy);
            }
            const float v = std::sqrt(std::clamp(l, 0.0f, 1.0f)) * 255.0f + (Hash(static_cast<int>(x), static_cast<int>(y), 77) - 0.5f) * 3.0f;
            uint8_t* p = &out[(static_cast<size_t>(y) * kStreetWidth + x) * 4u];
            p[0] = p[1] = p[2] = static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f));
            p[3] = 255;
        }
    }
    return out;
}

std::vector<uint8_t> PaintGlow(uint32_t size) {
    std::vector<uint8_t> out(static_cast<size_t>(size) * size * 4u, 255);
    for (uint32_t y = 0; y < size; ++y) {
        for (uint32_t x = 0; x < size; ++x) {
            const float d = glm::length((glm::vec2(x, y) + 0.5f) / static_cast<float>(size) * 2.0f - 1.0f);
            const float a = std::pow(std::max(0.0f, 1.0f - d), 2.2f);
            out[(static_cast<size_t>(y) * size + x) * 4u + 3u] = static_cast<uint8_t>(std::clamp(a * 255.0f + (Hash(static_cast<int>(x), static_cast<int>(y), 5) - 0.5f) * 1.5f, 0.0f, 255.0f));
        }
    }
    return out;
}

std::vector<uint8_t> PaintFigure(uint32_t w, uint32_t h) {
    std::vector<uint8_t> out(static_cast<size_t>(w) * h * 4u, 0);
    const auto limb = [](glm::vec2 p, glm::vec2 a, glm::vec2 b, float ra, float rb) {
        const glm::vec2 ab = b - a;
        const float t = std::clamp(glm::dot(p - a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
        return glm::length(p - a - ab * t) - std::lerp(ra, rb, t);
    };
    for (uint32_t y = 0; y < h; ++y) {
        for (uint32_t x = 0; x < w; ++x) {
            const glm::vec2 p((static_cast<float>(x) + 0.5f) / static_cast<float>(w) - 0.5f, 2.0f - 2.0f * (static_cast<float>(y) + 0.5f) / static_cast<float>(h));
            float d = limb(p, {0.02f, 1.36f}, {0.0f, 0.92f}, 0.150f, 0.115f);
            d = std::min(d, limb(p, {-0.15f, 1.46f}, {0.17f, 1.42f}, 0.055f, 0.055f));
            d = std::min(d, limb(p, {0.02f, 1.46f}, {0.06f, 1.62f}, 0.062f, 0.046f));
            d = std::min(d, limb(p, {0.070f, 1.65f}, {0.105f, 1.75f}, 0.066f, 0.082f));
            d = std::min(d, limb(p, {-0.19f, 1.43f}, {-0.23f, 1.06f}, 0.048f, 0.036f));
            d = std::min(d, limb(p, {-0.23f, 1.06f}, {-0.20f, 0.62f}, 0.036f, 0.026f));
            d = std::min(d, limb(p, {0.20f, 1.40f}, {0.25f, 1.02f}, 0.048f, 0.036f));
            d = std::min(d, limb(p, {0.25f, 1.02f}, {0.27f, 0.58f}, 0.036f, 0.026f));
            d = std::min(d, limb(p, {-0.07f, 0.92f}, {-0.09f, 0.48f}, 0.085f, 0.055f));
            d = std::min(d, limb(p, {-0.09f, 0.48f}, {-0.10f, 0.05f}, 0.055f, 0.038f));
            d = std::min(d, limb(p, {0.07f, 0.92f}, {0.10f, 0.50f}, 0.085f, 0.055f));
            d = std::min(d, limb(p, {0.10f, 0.50f}, {0.07f, 0.05f}, 0.055f, 0.038f));
            out[(static_cast<size_t>(y) * w + x) * 4u + 3u] = static_cast<uint8_t>(255.0f * (1.0f - Soft(-0.012f, 0.014f, d)));
        }
    }
    return out;
}

std::string ResolveText(std::string_view key_or_text, int language) {
    if (key_or_text.starts_with("pc_")) return PcNoteText(key_or_text, language);
    return std::string(key_or_text);
}

}

void NightHubView::Reset() {
    focus_ = 0;
    hovered_ = -1;
    flash_ = 0.0f;
    repeat_timer_ = 0.0f;
    repeat_dir_ = 0;
}

NightHubView::Result NightHubView::Update(Game& game, PcSettingsSource& source, const MenuInput& input, float dt) {
    flash_ += dt * 60.0f;
    dt_ += dt;
    auto sound = [&](const char* ev) {
        if (game.Audio()) game.Audio()->PostEvent(ev, nullptr);
    };

    if (input.back || input.close) {
        sound(kCancelSound);
        return Result::Back;
    }

    const NightHubSnapshot data = source.NightHubData();
    const HubLayout lay = BuildLayout(data);
    const int count = static_cast<int>(lay.rows.size());
    if (count <= 0) return Result::Stay;
    focus_ = std::clamp(focus_, 0, count - 1);

    bool up = input.subtitle_up;
    bool down = input.subtitle_down;
    const uint32_t dirs = input.held_dirs & (kRawUp | kRawDown);
    if (dirs != 0 && dirs == repeat_dir_) {
        repeat_timer_ -= dt;
        if (repeat_timer_ <= 0.0f) {
            repeat_timer_ = 0.12f;
            if (dirs & kRawUp) up = true;
            if (dirs & kRawDown) down = true;
        }
    } else {
        repeat_dir_ = dirs;
        repeat_timer_ = 0.30f;
    }

    if (up) {
        focus_ = (focus_ - 1 + count) % count;
        flash_ = 0.0f;
        sound(kCursorSound);
    } else if (down) {
        focus_ = (focus_ + 1) % count;
        flash_ = 0.0f;
        sound(kCursorSound);
    }

    hovered_ = -1;
    if (input.pointer_valid) {
        const glm::vec2 p = PointerToCanvas(input.pointer);
        for (const auto& row : lay.rows) {
            if (InRect(p, kLeftX0 - 16.0f, row.y0, kLeftX1 + 12.0f, row.y1)) {
                hovered_ = row.flat_index;
                if (focus_ != row.flat_index) {
                    focus_ = row.flat_index;
                    flash_ = 0.0f;
                    sound(kCursorSound);
                }
                if (input.click && row.item) {
                    sound(kSelectSound);
                    source.Activate(row.item->id);
                    return Result::Activated;
                }
                break;
            }
        }
    }

    if (input.accept) {
        if (const NightHubItem* item = lay.rows[static_cast<size_t>(focus_)].item) {
            sound(kSelectSound);
            source.Activate(item->id);
            return Result::Activated;
        }
    }

    return Result::Stay;
}

void NightHubView::DrawStreet(ui::UiBatch& batch, const UiCanvas& canvas, UiAssets& assets, const NightHubItem* item) {
    if (!street_) {
        street_ = assets.MakeTexture("ui:night_street", kStreetWidth, kStreetHeight, PaintStreet());
        glow_ = assets.MakeTexture("ui:night_glow", 128, 128, PaintGlow(128));
        figure_ = assets.MakeTexture("ui:night_figure", 128, 256, PaintFigure(128, 256));
    }
    const float dt = std::clamp(std::exchange(dt_, 0.0f), 0.0f, 0.1f);
    const bool first = time_ <= 0.0f;
    time_ += std::max(dt, 1.0e-4f);
    if (item) {
        const float k = first ? 1.0f : 1.0f - std::exp(-dt * 5.0f);
        lamp_colour_ += (item->lamp_colour - lamp_colour_) * k;
        fog_ += (item->fog - fog_) * k;
        for (size_t i = 0; i < lamps_.size(); ++i) {
            constexpr std::array<int, 10> kOrder{0, 7, 3, 9, 4, 6, 2, 8, 5, 1};
            const float to = kOrder[i] < item->lamps ? 1.0f : 0.0f;
            lamps_[i] += (to - lamps_[i]) * (first ? 1.0f : 1.0f - std::exp(-dt * (4.0f + 5.0f * Hash(static_cast<int>(i), 3))));
        }
        for (size_t i = 0; i < figures_.size(); ++i) {
            const float to = static_cast<int>(i) < item->figures ? 1.0f : 0.0f;
            figures_[i] += (to - figures_[i]) * (first ? 1.0f : 1.0f - std::exp(-dt * (1.4f + 2.5f * Hash(static_cast<int>(i), 4))));
        }
    }
    const auto sprite = [&](uint32_t texture, glm::vec2 a, glm::vec2 b, glm::vec4 colour, ui::UiBlend blend) {
        if (colour.a <= 0.002f) return;
        batch.Quad(canvas.ToTarget(a), canvas.ToTarget(b), {0.0f, 0.0f}, {1.0f, 1.0f}, colour, ui::UiDrawParams::Plain(texture), ui::UiShade::Material, blend);
    };
    const auto on = [](float x, float h, float z) { return kVanish + glm::vec2(x, kEye - h) * (kFocal / z); };
    float burning = 0.0f;
    for (const float l : lamps_) burning += 0.1f * l;
    const glm::vec3 light = glm::mix(glm::vec3(0.55f, 0.68f, 0.90f) * 0.55f, lamp_colour_, 0.35f + 0.55f * burning);
    sprite(street_, {0.0f, 0.0f}, {UiCanvas::kWidth, UiCanvas::kHeight}, glm::vec4(light * (0.50f + 0.34f * burning), 1.0f), ui::UiBlend::Alpha);
    constexpr std::array<float, 5> kDepths{84.0f, 54.0f, 35.0f, 23.0f, 14.5f};
    for (size_t d = 0; d < kDepths.size(); ++d) {
        const float z = kDepths[d];
        for (int side = 0; side < 2; ++side) {
            const size_t i = d * 2 + static_cast<size_t>(side);
            const float x = side ? 6.4f : -6.4f;
            const float bad = Hash(static_cast<int>(i), 8) > 0.62f ? Soft(0.86f, 0.93f, SmoothNoise(time_ * 7.0f, static_cast<float>(i), 11)) : 0.0f;
            const float l = lamps_[i] * (1.0f - 0.75f * bad);
            const glm::vec2 head = on(x * 0.86f, 7.0f, z), foot = on(x * 0.86f, 0.0f, z);
            const float s = kFocal / z;
            const float through = std::exp(-z / 90.0f);
            const glm::vec2 post = on(x, 0.0f, z), post_top = on(x, 7.2f, z);
            const float thick = std::max(0.09f * s, 0.8f);
            DrawSolid(batch, canvas, post.x - thick * 0.5f, post_top.y, post.x + thick * 0.5f, post.y, {0.004f, 0.004f, 0.006f, 0.9f * through});
            DrawSolid(batch, canvas, std::min(post.x, head.x), post_top.y, std::max(post.x, head.x), post_top.y + std::max(thick * 0.7f, 0.8f), {0.004f, 0.004f, 0.006f, 0.9f * through});
            const glm::vec3 hot = glm::mix(lamp_colour_, glm::vec3(1.0f), 0.45f);
            const float wide = s * (2.6f + 3.2f * fog_), pool = s * 5.2f;
            sprite(glow_, head - glm::vec2(wide), head + glm::vec2(wide), glm::vec4(lamp_colour_, l * (0.34f + 0.22f * fog_)), ui::UiBlend::Additive);
            sprite(glow_, head - glm::vec2(s * 0.75f), head + glm::vec2(s * 0.75f), glm::vec4(hot, l), ui::UiBlend::Additive);
            sprite(glow_, head - glm::vec2(s * 0.32f, s * 0.2f), head + glm::vec2(s * 0.32f, s * 0.2f), glm::vec4(1.0f, 1.0f, 1.0f, l), ui::UiBlend::Additive);
            sprite(glow_, foot - glm::vec2(pool, pool * 0.24f), foot + glm::vec2(pool, pool * 0.24f), glm::vec4(lamp_colour_, l * 0.30f), ui::UiBlend::Additive);
            const glm::vec2 wet = on(x * 0.62f, 0.0f, z * 0.72f);
            sprite(glow_, wet - glm::vec2(s * 0.42f, s * 0.9f), wet + glm::vec2(s * 0.42f, s * 2.0f), glm::vec4(lamp_colour_, l * 0.34f), ui::UiBlend::Additive);
        }
        for (size_t f = 0; f < figures_.size(); ++f) {
            constexpr std::array<glm::vec2, 12> kStand{{{0.3f, 17.0f}, {-2.3f, 25.0f}, {2.9f, 21.0f}, {-1.1f, 33.0f}, {-2.9f, 13.6f}, {1.7f, 28.0f}, {3.3f, 14.0f}, {-3.6f, 20.0f},
                                                       {1.2f, 42.0f}, {-1.0f, 24.0f}, {4.4f, 30.0f}, {-5.0f, 29.0f}}};
            const glm::vec2 at = kStand[f];
            const float nearer = d + 1 < kDepths.size() ? kDepths[d + 1] : 0.0f;
            if (at.y > z || at.y <= nearer) continue;
            const float sway = 0.05f * std::sin(time_ * (0.5f + 0.4f * Hash(static_cast<int>(f), 6)) + 6.0f * Hash(static_cast<int>(f), 7));
            const glm::vec2 feet = on(at.x + sway, 0.0f, at.y);
            const float tall = (1.95f + 0.45f * Hash(static_cast<int>(f), 9)) * kFocal / at.y, half = tall * 0.25f;
            const bool turned = Hash(static_cast<int>(f), 10) > 0.5f;
            const float a = figures_[f] * std::exp(-at.y * (0.004f + 0.010f * fog_)) * 0.97f;
            batch.Quad(canvas.ToTarget({feet.x - half, feet.y - tall}), canvas.ToTarget({feet.x + half, feet.y}), {turned ? 1.0f : 0.0f, 0.0f}, {turned ? 0.0f : 1.0f, 1.0f},
                       {0.0f, 0.0f, 0.0f, a}, ui::UiDrawParams::Plain(figure_), ui::UiShade::Material, ui::UiBlend::Alpha);
        }
    }
    for (int i = 0; i < 7; ++i) {
        const float drift = std::fmod(time_ * (5.0f + 4.0f * Hash(i, 12)) + 1500.0f * Hash(i, 13), 1500.0f) - 200.0f;
        const float y = 318.0f + 60.0f * Hash(i, 14), w = 260.0f + 220.0f * Hash(i, 15);
        sprite(glow_, {drift + 180.0f - w, y - 46.0f}, {drift + 180.0f + w, y + 52.0f}, glm::vec4(light * 0.55f, 0.16f * fog_), ui::UiBlend::Additive);
    }
    DrawHGrad(batch, canvas, 0.0f, 480.0f, 0.0f, UiCanvas::kHeight, {0.006f, 0.007f, 0.010f, 0.985f}, {0.006f, 0.007f, 0.010f, 0.93f});
    DrawHGrad(batch, canvas, 480.0f, 800.0f, 0.0f, UiCanvas::kHeight, {0.006f, 0.007f, 0.010f, 0.93f}, {0.006f, 0.007f, 0.010f, 0.0f});
    DrawVGrad(batch, canvas, 480.0f, UiCanvas::kWidth, 330.0f, 450.0f, {0.006f, 0.007f, 0.010f, 0.0f}, {0.006f, 0.007f, 0.010f, 0.86f});
    DrawVGrad(batch, canvas, 480.0f, UiCanvas::kWidth, 450.0f, UiCanvas::kHeight, {0.006f, 0.007f, 0.010f, 0.86f}, {0.006f, 0.007f, 0.010f, 0.97f});
    DrawVGrad(batch, canvas, 480.0f, UiCanvas::kWidth, 0.0f, 130.0f, {0.006f, 0.007f, 0.010f, 0.92f}, {0.006f, 0.007f, 0.010f, 0.0f});
}

void NightHubView::Draw(ui::UiBatch& batch, const UiCanvas& canvas, UiAssets& assets, const PcSettingsSource& source,
                        const PromptStyle& prompts, int language) {
    UiFont* font = assets.Font(UiFontType::PcSystem, language);
    if (!font) return;

    const NightHubSnapshot data = source.NightHubData();
    const HubLayout lay = BuildLayout(data);
    const bool rtl = language == dialog::kArabic;

    auto text_line = [&](std::string_view words, float size, float x0, float y0, float x1, float y1, ui::TextAlign align, glm::vec4 color) {
        ui::TextStyle st;
        st.font = &font->font;
        st.font_width = size;
        st.font_height = size;
        st.line_space = size * 0.25f;
        ui::TextLayout layout = ui::LayoutText(words, st, 0.0f);
        if (layout.width > (x1 - x0) && layout.width > 1.0f) {
            const float shrink = (x1 - x0) / layout.width;
            st.font_width = std::max(9.0f, size * shrink);
            st.font_height = std::max(9.0f, size * shrink);
            layout = ui::LayoutText(words, st, 0.0f);
        }
        ui::PlaceText(layout, {x0, y0}, {x1, y1}, align, align, ui::TextAlign::Center, rtl);
        DrawText(batch, canvas, *font, layout, color, ui::UiBlend::Alpha);
    };

    auto text_wrap = [&](std::string_view words, float size, float x0, float y0, float x1, float y1, glm::vec4 color) -> float {
        ui::TextStyle st;
        st.font = &font->font;
        st.font_width = size;
        st.font_height = size;
        st.line_space = size * 0.36f;
        ui::TextLayout layout = ui::LayoutText(words, st, x1 - x0);
        ui::PlaceText(layout, {x0, y0}, {x1, y1}, ui::TextAlign::Start, ui::TextAlign::Start, ui::TextAlign::Start, rtl);
        DrawText(batch, canvas, *font, layout, color, ui::UiBlend::Alpha);
        return y0 + layout.height;
    };

    DrawSolid(batch, canvas, 0.0f, 0.0f, UiCanvas::kWidth, UiCanvas::kHeight, {0.006f, 0.007f, 0.010f, 1.0f});
    const int chosen = lay.rows.empty() ? -1 : std::clamp(focus_, 0, static_cast<int>(lay.rows.size()) - 1);
    DrawStreet(batch, canvas, assets, chosen >= 0 ? lay.rows[static_cast<size_t>(chosen)].item : nullptr);

    text_line(PcText("pc_survival", language), 28.0f, kLeftX0, kHeaderY0, 620.0f, kHeaderY1, ui::TextAlign::Start, {0.98f, 0.98f, 1.0f, 0.96f});
    {
        std::string status = std::format("{}  ${}", PcText("pc_armory_credits", language), data.credits);
        if (data.best_wave > 0) {
            const std::string best = PcNoteText(std::format("pc_survival_best{}{}", kPcNoteArgument, data.best_wave), language);
            std::string best_clean = std::string(PcText("pc_survival_best", language));
            if (const size_t pos = best_clean.find("{}"); pos != std::string::npos) {
                best_clean.replace(pos, 2, std::to_string(data.best_wave));
            } else {
                best_clean = best;
            }
            status = std::format("{}    /    {}", best_clean, status);
        }
        text_line(status, 15.5f, 680.0f, kHeaderY0 + 6.0f, kRightX1, kHeaderY1, ui::TextAlign::End, {0.82f, 0.84f, 0.88f, 0.72f});
    }
    DrawPtHairline(batch, canvas, kLeftX0, kRightX1, kHeaderLineY, 0.24f);

    for (const auto& sec : lay.sections) {
        text_line(PcText(sec.title_key, language), 15.0f, kLeftX0, sec.y0, kLeftX1, sec.line_y - 2.0f, ui::TextAlign::Start,
                  {0.78f, 0.80f, 0.84f, 0.64f});
        DrawPtHairline(batch, canvas, kLeftX0, kLeftX1, sec.line_y, 0.20f);
    }

    const float ramp = std::clamp(flash_ / 6.0f, 0.0f, 1.0f);
    const float glow_peak = 0.18f + 0.08f * (1.0f - ramp * ramp * (3.0f - 2.0f * ramp));
    const int count = static_cast<int>(lay.rows.size());
    const int clamped_focus = count > 0 ? std::clamp(focus_, 0, count - 1) : -1;

    for (const auto& row : lay.rows) {
        if (!row.item) continue;
        const bool sel = row.flat_index == clamped_focus;
        const bool hov = row.flat_index == hovered_;
        if (sel) {
            DrawPtGlowBar(batch, canvas, kLeftX0 - 18.0f, row.y0 + 2.0f, kLeftX1 + 14.0f, row.y1 - 2.0f, glow_peak);
        } else if (hov) {
            DrawPtGlowBar(batch, canvas, kLeftX0 - 18.0f, row.y0 + 2.0f, kLeftX1 + 14.0f, row.y1 - 2.0f, 0.10f);
        }
        const bool has_tag = !row.item->tag.empty();
        const float label_x1 = has_tag ? (kLeftX1 - 134.0f) : (kLeftX1 - 8.0f);
        text_line(ResolveText(row.item->label_key, language), 19.0f, kLeftX0 + 8.0f, row.y0, label_x1, row.y1, ui::TextAlign::Start,
                  {1.0f, 1.0f, 1.0f, sel ? 1.0f : 0.72f});
        if (has_tag) {
            const std::string tag_str = row.item->tag_is_key ? ResolveText(row.item->tag, language) : row.item->tag;
            text_line(tag_str, 14.5f, kLeftX1 - 128.0f, row.y0, kLeftX1 - 8.0f, row.y1, ui::TextAlign::End,
                      {0.92f, 0.94f, 0.96f, sel ? 0.94f : 0.48f});
        }
    }

    if (clamped_focus >= 0 && lay.rows[static_cast<size_t>(clamped_focus)].item) {
        const NightHubItem& cur = *lay.rows[static_cast<size_t>(clamped_focus)].item;
        const auto lines = [&](const std::string& key, float size) {
            if (key.empty()) return 0.0f;
            ui::TextStyle st;
            st.font = &font->font;
            st.font_width = st.font_height = size;
            st.line_space = size * 0.36f;
            return ui::LayoutText(ResolveText(key, language), st, kRightX1 - 12.0f - kRightX0).height + 12.0f;
        };
        const float height = 62.0f + lines(cur.note, 17.5f) + lines(cur.detail_sub, 15.5f) + 34.0f * static_cast<float>(cur.stats.size());
        float ry = std::max(120.0f, kFooterLineY - 18.0f - height);

        const bool has_tag = !cur.tag.empty();
        const float title_x1 = has_tag ? (kRightX1 - 160.0f) : kRightX1;
        text_line(ResolveText(cur.label_key, language), 26.0f, kRightX0, ry, title_x1, ry + 38.0f, ui::TextAlign::Start,
                  {1.0f, 1.0f, 1.0f, 0.98f});
        if (has_tag) {
            const std::string tag_str = cur.tag_is_key ? ResolveText(cur.tag, language) : cur.tag;
            text_line(tag_str, 17.0f, kRightX1 - 154.0f, ry + 4.0f, kRightX1, ry + 38.0f, ui::TextAlign::End,
                      {0.90f, 0.92f, 0.95f, 0.78f});
        }
        ry += 48.0f;
        DrawPtHairline(batch, canvas, kRightX0, kRightX1, ry, 0.28f);
        ry += 14.0f;

        if (!cur.note.empty()) {
            const std::string desc = ResolveText(cur.note, language);
            ry = text_wrap(desc, 17.5f, kRightX0, ry, kRightX1 - 12.0f, ry + 180.0f, {0.88f, 0.90f, 0.93f, 0.86f});
            ry += 12.0f;
        }

        if (!cur.detail_sub.empty()) {
            const std::string sub = ResolveText(cur.detail_sub, language);
            ry = text_wrap(sub, 15.5f, kRightX0, ry, kRightX1 - 12.0f, ry + 120.0f, {0.78f, 0.80f, 0.84f, 0.70f});
            ry += 12.0f;
        }

        if (!cur.stats.empty()) {
            for (const auto& st : cur.stats) {
                if (ry > kFooterLineY - 30.0f) break;
                DrawPtHairline(batch, canvas, kRightX0, kRightX1, ry, 0.14f);
                const float sy0 = ry + 1.0f;
                const float sy1 = sy0 + 32.0f;
                text_line(ResolveText(st.label_key, language), 15.0f, kRightX0, sy0, kRightX0 + 280.0f, sy1, ui::TextAlign::Start,
                          {0.74f, 0.76f, 0.80f, 0.66f});
                const std::string val = st.value_is_key ? ResolveText(st.value, language) : st.value;
                text_line(val, 16.5f, kRightX0 + 286.0f, sy0, kRightX1, sy1, ui::TextAlign::End, {0.98f, 0.98f, 1.0f, 0.94f});
                ry = sy1 + 1.0f;
            }
            DrawPtHairline(batch, canvas, kRightX0, kRightX1, ry, 0.14f);
        }
    }

    DrawPtHairline(batch, canvas, kLeftX0, kRightX1, kFooterLineY, 0.20f);
    const std::string hint = std::format("{{accept}} {}      {{back}} {}", PcText("pc_ok", language), PcText("pc_back", language));
    DrawPromptText(batch, canvas, assets, *font, hint, prompts, 15.5f, {kLeftX0, kFooterLineY + 8.0f}, {kRightX1, UiCanvas::kHeight - 10.0f},
                   ui::TextAlign::Center, ui::TextAlign::Center, {0.88f, 0.90f, 0.94f, 0.86f}, true);
}

}
