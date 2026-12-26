#pragma once

#include <array>
#include <cstdint>

#include <glm/vec3.hpp>

namespace pt {

inline constexpr uint32_t kFirstToneRecord = 200;
inline constexpr uint32_t kToneBaseRecord = 16;

enum class MaterialTone : uint8_t { Steel, Blued, Nickel, Gold, Rose, Copper, Bronze, Brass, Blue, Violet, Red, Green, Clear, Count };

inline constexpr std::array<glm::vec3, static_cast<size_t>(MaterialTone::Count)> kMaterialTones = {{
    {1.00f, 1.00f, 1.00f},
    {0.50f, 0.64f, 1.00f},
    {1.00f, 0.95f, 0.87f},
    {1.00f, 0.78f, 0.40f},
    {1.00f, 0.74f, 0.64f},
    {1.00f, 0.64f, 0.46f},
    {1.00f, 0.72f, 0.44f},
    {1.00f, 0.84f, 0.54f},
    {0.30f, 0.52f, 1.00f},
    {0.74f, 0.38f, 1.00f},
    {1.00f, 0.26f, 0.22f},
    {0.38f, 1.00f, 0.52f},
    {0.55f, 0.55f, 0.55f},
}};

}
