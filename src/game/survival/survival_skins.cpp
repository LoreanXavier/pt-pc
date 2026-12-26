#include "game/survival/survival_skins.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "engine/render/texture_manager.h"
#include "game/survival/survival_boons.h"

namespace pt::game {
namespace {

inline uint32_t Hash2(int x, int y, uint32_t seed) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

inline float HashF(int x, int y, uint32_t seed) {
    return static_cast<float>(Hash2(x, y, seed) & 0x00FFFFFFu) / 16777216.0f;
}

inline float Smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float TileNoise(float u, float v, int period, uint32_t seed) {
    const float fx = u * static_cast<float>(period);
    const float fy = v * static_cast<float>(period);
    const int x0 = static_cast<int>(std::floor(fx));
    const int y0 = static_cast<int>(std::floor(fy));
    const float tx = Smooth(fx - static_cast<float>(x0));
    const float ty = Smooth(fy - static_cast<float>(y0));
    auto wrap = [period](int i) {
        int m = i % period;
        return m < 0 ? m + period : m;
    };
    const int ix0 = wrap(x0), ix1 = wrap(x0 + 1);
    const int iy0 = wrap(y0), iy1 = wrap(y0 + 1);
    const float a = HashF(ix0, iy0, seed);
    const float b = HashF(ix1, iy0, seed);
    const float c = HashF(ix0, iy1, seed);
    const float d = HashF(ix1, iy1, seed);
    return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * ty;
}

float TileFbm(float u, float v, int base_period, int octaves, uint32_t seed) {
    float sum = 0.0f;
    float amp = 0.5f;
    float norm = 0.0f;
    int p = base_period;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * TileNoise(u, v, p, seed + static_cast<uint32_t>(i) * 97u);
        norm += amp;
        amp *= 0.5f;
        p *= 2;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

inline uint8_t ToU8(float v) {
    return static_cast<uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
}

inline glm::vec3 Lerp3(const glm::vec3& a, const glm::vec3& b, float t) {
    return a + (b - a) * std::clamp(t, 0.0f, 1.0f);
}

const std::array<SurvivalSkinDef, kSurvivalSkinCount>& BuildSkinTable() {
    using R = SkinRarity;
    using L = ReloadStyle;
    static const std::array<SurvivalSkinDef, kSurvivalSkinCount> kTable = {{
        {0, "Factory Standard", R::Factory, L::Standard, 0, 0, 0},
        {1, "Blued Steel", R::Factory, L::Standard, 300, 25, 0},
        {2, "Brushed Nickel", R::Factory, L::Standard, 400, 75, 0},
        {3, "Matte Obsidian", R::Factory, L::Standard, 200, 0, 0},
        {4, "Parkered Olive", R::Factory, L::Standard, 250, 0, 0},
        {5, "Desert Sand", R::Factory, L::Standard, 250, 0, 0},
        {6, "Slate Titanium", R::Factory, L::Standard, 300, 0, 0},
        {7, "Gunmetal Ash", R::Factory, L::Standard, 250, 0, 0},
        {8, "Midnight Navy", R::Factory, L::Standard, 300, 0, 0},
        {9, "Forest Ranger", R::Factory, L::Standard, 300, 0, 0},
        {10, "Cold Iron", R::Factory, L::Standard, 220, 0, 0},
        {11, "Police Service", R::Factory, L::Standard, 350, 0, 0},

        {12, "Carbon Fiber", R::Tactical, L::Tactical, 650, 0, 0},
        {13, "Urban Digital", R::Tactical, L::Standard, 450, 0, 0},
        {14, "Woodland Camo", R::Tactical, L::Standard, 450, 0, 0},
        {15, "Arctic Ghost", R::Tactical, L::Tactical, 600, 0, 0},
        {16, "Night Tiger", R::Tactical, L::Tactical, 650, 0, 0},
        {17, "Crimson Tiger", R::Tactical, L::Tactical, 800, 0, 0},
        {18, "Desert Storm", R::Tactical, L::Standard, 480, 0, 0},
        {19, "Hex Spec-Ops", R::Tactical, L::Tactical, 850, 0, 0},
        {20, "Hazard Stripe", R::Tactical, L::Standard, 550, 0, 0},
        {21, "Stealth Splinter", R::Tactical, L::Tactical, 750, 0, 0},
        {22, "Moss Swamp", R::Tactical, L::Standard, 500, 0, 0},
        {23, "Copper Tactical", R::Tactical, L::Tactical, 780, 0, 0},
        {24, "Phosphor Night", R::Tactical, L::Tactical, 880, 0, 0},
        {25, "Ballistic Kevlar", R::Tactical, L::Tactical, 900, 0, 0},

        {26, "Damascus Steel", R::Artisan, L::Gunslinger, 1500, 0, 0},
        {27, "Case Hardened", R::Artisan, L::Gunslinger, 1800, 0, 0},
        {28, "Solid Gold", R::Artisan, L::Gunslinger, 2200, 100, 0},
        {29, "Mirror Chrome", R::Artisan, L::Gunslinger, 1700, 0, 0},
        {30, "Rose Gold Filigree", R::Artisan, L::Gunslinger, 2000, 0, 0},
        {31, "Silver Engraving", R::Artisan, L::Gunslinger, 1650, 0, 0},
        {32, "Royal Ivory", R::Artisan, L::Standard, 1250, 0, 0},
        {33, "Emerald Marble", R::Artisan, L::Standard, 1400, 0, 0},
        {34, "Obsidian & Gold", R::Artisan, L::Gunslinger, 2400, 0, 0},
        {35, "Cobalt Anodized", R::Artisan, L::Tactical, 1200, 0, 0},
        {36, "Amethyst Anodized", R::Artisan, L::Tactical, 1250, 0, 0},
        {37, "Ruby Lacquer", R::Artisan, L::Gunslinger, 1450, 0, 0},
        {38, "Bronze Patina", R::Artisan, L::Standard, 1150, 0, 0},
        {39, "Copper Damascus", R::Artisan, L::Gunslinger, 1950, 0, 0},

        {40, "Bloodstained", R::Horror, L::Tactical, 1600, 0, 1},
        {41, "Silent Rust", R::Horror, L::Gunslinger, 2000, 0, 3},
        {42, "Fog & Ash", R::Horror, L::Standard, 1650, 0, 0},
        {43, "Red Hallway", R::Horror, L::Tactical, 2400, 0, 0},
        {44, "Lisa's Dress", R::Horror, L::Tactical, 2200, 0, 0},
        {45, "Torn Photograph", R::Horror, L::Standard, 1750, 0, 0},
        {46, "Fetus Sink", R::Horror, L::Standard, 1900, 0, 0},
        {47, "Asylum Tile", R::Horror, L::Standard, 1850, 0, 0},
        {48, "Hanging Lamp", R::Horror, L::Gunslinger, 2300, 0, 0},
        {49, "Paper Bag", R::Horror, L::Standard, 1700, 0, 0},
        {50, "Chandelier Bone", R::Horror, L::Tactical, 2100, 0, 0},
        {51, "Plague Copper", R::Horror, L::Standard, 1950, 0, 0},
        {52, "Noir Detective", R::Horror, L::Gunslinger, 2600, 0, 0},
        {53, "Siren Warning", R::Horror, L::Tactical, 2500, 0, 0},

        {54, "204863 Static", R::Mythic, L::Telekinetic, 5000, 0, 7},
        {55, "Eclipse", R::Mythic, L::Telekinetic, 5200, 0, 0},
        {56, "Crimson Void", R::Mythic, L::Telekinetic, 5500, 0, 0},
        {57, "Spectral UV", R::Mythic, L::Telekinetic, 4800, 0, 0},
        {58, "Magma Core", R::Mythic, L::Telekinetic, 5400, 0, 0},
        {59, "Prism Fade", R::Mythic, L::Telekinetic, 6000, 0, 0},
        {60, "Radioactive", R::Mythic, L::Telekinetic, 4600, 0, 0},
        {61, "Astral Gold", R::Mythic, L::Telekinetic, 6500, 0, 0},
        {62, "Blood Moon", R::Mythic, L::Telekinetic, 6200, 0, 0},
        {63, "The Dawn (204863)", R::Mythic, L::Telekinetic, 8500, 0, 0},
    }};
    return kTable;
}

}

const std::array<SurvivalSkinDef, kSurvivalSkinCount>& SurvivalSkins() {
    return BuildSkinTable();
}

const SurvivalSkinDef& SurvivalSkin(int id) {
    const auto& table = BuildSkinTable();
    return table[static_cast<size_t>(std::clamp(id, 0, kSurvivalSkinCount - 1))];
}

const std::array<SurvivalTorchDef, kSurvivalTorchCount>& SurvivalTorches() {
    static const std::array<SurvivalTorchDef, kSurvivalTorchCount> kTorches = {{
        {0, "pc_torch_white", 0, 0, 0, {1.0f, 1.0f, 1.0f}},
        {1, "pc_torch_amber", 800, 50, 0, {1.15f, 0.86f, 0.55f}},
        {2, "pc_torch_red", 1500, 100, 0, {1.70f, 0.32f, 0.26f}},
        {3, "pc_torch_uv", 1000, 0, 2, {0.52f, 0.84f, 1.48f}},
        {4, "pc_torch_emerald", 1200, 0, 5, {0.48f, 1.32f, 0.62f}},
    }};
    return kTorches;
}

const SurvivalTorchDef& SurvivalTorch(int id) {
    const auto& table = SurvivalTorches();
    return table[static_cast<size_t>(std::clamp(id, 0, kSurvivalTorchCount - 1))];
}

const std::array<DailyMutatorDef, kSurvivalDailyMutatorCount>& DailyMutators() {
    constexpr auto Starts = [](SurvivalBoon boon) { return static_cast<int>(boon); };
    static const std::array<DailyMutatorDef, kSurvivalDailyMutatorCount> kMutators = {{
        {0, "pc_daily_mut_bloodmoon", "pc_daily_mut_bloodmoon_note", 1.5f, 1.20f, 1.00f, 1.05f, 1.00f, 1.00f, 2.00f, 1.00f, 1.00f, 1.00f, 1.00f,
         true, false, false, false, false, Starts(SurvivalBoon::SteadyHands)},
        {1, "pc_daily_mut_blackout", "pc_daily_mut_blackout_note", 1.4f, 1.05f, 0.95f, 1.00f, 1.00f, 1.00f, 1.15f, 1.00f, 1.00f, 1.00f, 2.00f,
         false, true, false, false, false, Starts(SurvivalBoon::SearingLight)},
        {2, "pc_daily_mut_glass", "pc_daily_mut_glass_note", 1.5f, 1.05f, 1.00f, 1.00f, 0.60f, 1.50f, 1.25f, 1.25f, 1.05f, 1.00f, 1.00f,
         false, false, false, false, false, Starts(SurvivalBoon::QuickHands)},
        {3, "pc_daily_mut_iron", "pc_daily_mut_iron_note", 1.4f, 1.05f, 1.15f, 1.05f, 1.00f, 1.35f, 1.15f, 1.00f, 1.00f, 0.85f, 1.00f,
         false, false, false, true, false, Starts(SurvivalBoon::Buckshot)},
        {4, "pc_daily_mut_lisa", "pc_daily_mut_lisa_note", 1.6f, 1.08f, 1.00f, 1.00f, 1.00f, 1.10f, 1.10f, 1.08f, 1.00f, 1.15f, 1.15f,
         false, false, false, false, true, Starts(SurvivalBoon::LongLegs)},
        {5, "pc_daily_mut_fog", "pc_daily_mut_fog_note", 1.4f, 1.12f, 0.75f, 1.15f, 1.00f, 1.00f, 1.15f, 1.00f, 1.00f, 1.10f, 1.20f,
         false, false, true, false, false, Starts(SurvivalBoon::DeepPockets)},
        {6, "pc_daily_mut_trigger", "pc_daily_mut_trigger_note", 1.4f, 1.08f, 1.00f, 1.30f, 1.00f, 1.00f, 1.00f, 1.15f, 1.35f, 1.40f, 1.00f,
         false, false, false, false, false, Starts(SurvivalBoon::DeepPockets)},
        {7, "pc_daily_mut_echo", "pc_daily_mut_echo_note", 2.0f, 1.22f, 1.12f, 1.20f, 0.85f, 1.25f, 1.35f, 1.15f, 1.10f, 1.15f, 1.20f,
         true, false, true, false, true, Starts(SurvivalBoon::LastBreath)},
    }};
    return kMutators;
}

const DailyMutatorDef& DailyMutatorForDate(int yyyymmdd) {
    uint32_t h = static_cast<uint32_t>(std::max(0, yyyymmdd)) * 2654435761u;
    h ^= h >> 16;
    return DailyMutators()[h % static_cast<uint32_t>(kSurvivalDailyMutatorCount)];
}

const DailyMutatorDef& DailyMutatorById(int id) {
    return DailyMutators()[static_cast<size_t>(std::clamp(id, 0, kSurvivalDailyMutatorCount - 1))];
}

const char* SkinRarityKey(SkinRarity rarity) {
    switch (rarity) {
        case SkinRarity::Factory: return "pc_skin_rarity_factory";
        case SkinRarity::Tactical: return "pc_skin_rarity_tactical";
        case SkinRarity::Artisan: return "pc_skin_rarity_artisan";
        case SkinRarity::Horror: return "pc_skin_rarity_horror";
        case SkinRarity::Mythic: return "pc_skin_rarity_mythic";
    }
    return "pc_skin_rarity_factory";
}

const char* ReloadStyleKey(ReloadStyle style) {
    switch (style) {
        case ReloadStyle::Standard: return "pc_reload_standard";
        case ReloadStyle::Tactical: return "pc_reload_tactical";
        case ReloadStyle::Gunslinger: return "pc_reload_gunslinger";
        case ReloadStyle::Telekinetic: return "pc_reload_telekinetic";
    }
    return "pc_reload_standard";
}

SurvivalPayout ComputeSurvivalCredits(const SurvivalPayoutInput& in) {
    SurvivalPayout out;
    const int waves = std::max(0, in.waves_cleared);
    for (int w = 1; w <= waves; ++w) {
        out.wave_credits += 35 + 12 * w;
    }
    out.combat_credits = std::max(0, in.kills) * 4
                       + std::max(0, in.headshots) * 8
                       + std::max(0, in.best_chain) * 15
                       + std::max(0, in.missions_done) * 120
                       + std::max(0, in.bosses_down) * 350;
    if (in.daily) {
        out.multiplier = DailyMutatorById(in.daily_mutator).credits_mult;
    } else {
        static constexpr float kDiffMult[] = {0.8f, 1.0f, 1.4f, 2.0f, 3.0f};
        out.multiplier = kDiffMult[static_cast<size_t>(std::clamp(in.difficulty, 0, 4))];
    }
    const int scaled = static_cast<int>(std::lround(static_cast<float>(out.wave_credits + out.combat_credits) * out.multiplier));
    if (in.daily && in.daily_goal_fresh) {
        out.daily_bonus = std::min(2000, 1000 + std::max(0, in.daily_streak - 1) * 200);
    }
    out.total = std::max(0, scaled + out.daily_bonus);
    return out;
}

TorchTextureSet EnsureTorchTextures(TextureManager& textures, int torch_id) {
    TorchTextureSet out;
    if (torch_id <= 0 || torch_id >= kSurvivalTorchCount) return out;
    const std::string n_alb = std::format("survival_torch_{}_alb", torch_id);
    const std::string n_srm = std::format("survival_torch_{}_srm", torch_id);
    if (const uint32_t existing = textures.Find(n_alb); existing != TextureManager::kWhite) {
        out.body_albedo = existing;
        out.body_srm = textures.Find(n_srm);
        return out;
    }

    glm::vec3 col_a{0.48f, 0.30f, 0.11f}, col_b{0.26f, 0.15f, 0.05f}, srm{0.72f, 0.36f, 0.20f};
    switch (torch_id) {
        case 1:
            col_a = {0.50f, 0.32f, 0.12f};
            col_b = {0.28f, 0.17f, 0.06f};
            srm = {0.72f, 0.36f, 0.22f};
            break;
        case 2:
            col_a = {0.46f, 0.08f, 0.08f};
            col_b = {0.24f, 0.04f, 0.04f};
            srm = {0.70f, 0.35f, 0.20f};
            break;
        case 3:
            col_a = {0.11f, 0.30f, 0.60f};
            col_b = {0.05f, 0.16f, 0.36f};
            srm = {0.74f, 0.34f, 0.22f};
            break;
        case 4:
            col_a = {0.10f, 0.42f, 0.22f};
            col_b = {0.05f, 0.22f, 0.11f};
            srm = {0.72f, 0.36f, 0.20f};
            break;
        default:
            break;
    }

    const uint32_t sz = 128;
    const size_t pixels = static_cast<size_t>(sz) * static_cast<size_t>(sz);
    std::vector<uint8_t> alb(pixels * 4u), spec(pixels * 4u);
    const uint32_t seed = static_cast<uint32_t>(torch_id) * 97u + 13u;
    for (uint32_t y = 0; y < sz; ++y) {
        const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(sz);
        for (uint32_t x = 0; x < sz; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(sz);
            const size_t idx = (static_cast<size_t>(y) * sz + x) * 4u;
            const float grain = TileNoise(u * 0.5f, v * 4.0f, 16, seed) * 0.65f + TileFbm(u, v, 6, 3, seed + 29u) * 0.35f;
            const glm::vec3 c = Lerp3(col_b, col_a, 0.35f + 0.65f * grain);
            alb[idx + 0] = ToU8(c.r);
            alb[idx + 1] = ToU8(c.g);
            alb[idx + 2] = ToU8(c.b);
            alb[idx + 3] = 255;
            spec[idx + 0] = ToU8(srm.x);
            spec[idx + 1] = ToU8(std::clamp(srm.y + (0.5f - grain) * 0.10f, 0.14f, 0.72f));
            spec[idx + 2] = ToU8(srm.z);
            spec[idx + 3] = 255;
        }
    }
    const TextureMip m_alb{sz, sz, alb};
    const TextureMip m_srm{sz, sz, spec};
    const std::array<TextureMip, 1> a_mips{m_alb};
    const std::array<TextureMip, 1> s_mips{m_srm};
    out.body_albedo = textures.Create(n_alb, gpu::Format::R8G8B8A8Srgb, a_mips);
    out.body_srm = textures.Create(n_srm, gpu::Format::R8G8B8A8Unorm, s_mips);
    return out;
}

}
