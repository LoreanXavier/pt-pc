#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace pt {
class TextureManager;
}

namespace pt::game {

struct FinishRaster;

struct FinishSurface {
    std::string key;
    int gun = 0;
    std::vector<glm::vec3> position;
    std::vector<glm::vec3> normal;
    std::vector<glm::vec2> uv;
    std::vector<uint8_t> part;
    std::vector<uint8_t> channel;
    std::string base_path;
    std::string srm_path;
    std::string normal_path;
    std::mutex raster_mutex;
    std::shared_ptr<const FinishRaster> raster;
};

struct FinishTextures {
    uint32_t albedo = 0;
    uint32_t srm = 0;
    uint32_t normal = 0;
    uint32_t tones = 0;
    uint32_t glow = 0;
    glm::vec4 records{0.0f};
};

struct FinishGlow {
    glm::vec3 a{0.0f};
    glm::vec3 b{0.0f};
    int mode = 0;
    float strength = 0.0f;
};

void PrepareFinish(const std::shared_ptr<FinishSurface>& surface, int skin_id);
void KeepPreparing(const FinishSurface& surface, int skin_id);
bool FinishReady(TextureManager& textures, const std::shared_ptr<FinishSurface>& surface, int skin_id, bool wait, FinishTextures& out);
void NoteFinishShown(TextureManager& textures, uint32_t material_index, const FinishSurface* surface, int skin_id);

void DropFinishes();

FinishGlow SkinGlow(int skin_id);
glm::vec3 SkinLightColour(int skin_id, float time);

inline constexpr uint32_t kSwatchWidth = 132;
inline constexpr uint32_t kSwatchHeight = 84;
std::vector<uint8_t> FinishSwatch(int skin_id);

}
