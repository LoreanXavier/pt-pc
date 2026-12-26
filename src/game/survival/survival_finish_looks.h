#pragma once

#include <cstdint>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "engine/render/material_tones.h"

namespace pt::game {

enum class FinishZone : uint8_t { Slide, Cylinder, Barrel, Frame, Small, Grip, Forend, Count };

struct FinishPanel {
    glm::vec2 centre{0.0f};
    glm::vec2 half{0.0f};
};

struct FinishTexel {
    glm::vec3 p{0.0f};
    glm::vec3 n{0.0f, 1.0f, 0.0f};
    glm::vec2 q{0.0f};
    FinishZone zone = FinishZone::Slide;
    FinishPanel panel;
    float along = 0.0f;
    float edge = 8.0f;
    float cave = 8.0f;
    float shade = 1.0f;
    float grain = 0.0f;
    float side = 0.0f;
};

struct FinishSample {
    glm::vec3 colour{0.2f};
    float specular = 0.6f;
    float roughness = 0.4f;
    float reflection = 0.1f;
    MaterialTone tone = MaterialTone::Steel;
    float height = 0.0f;
    float glow = 0.0f;
    float phase = 0.0f;
};

FinishSample EvalFinish(int skin_id, const FinishTexel& t);

}
