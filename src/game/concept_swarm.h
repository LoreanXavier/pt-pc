#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "engine/render/mesh.h"

namespace pt {
struct DrawItem;
class SceneRenderer;
}

namespace pt::game {

class ConceptSwarm {
public:
    bool Load(std::span<const uint8_t> data, std::array<MeshData, 2> meshes, SceneRenderer& scene, uint64_t first_source,
              std::string* error);
    std::vector<std::unique_ptr<GpuMesh>> TakeMeshes();

    void SetClock(float door, float hall, const glm::vec3& tint);
    void Hide() { visible_ = false; }
    bool Visible() const { return visible_; }

    void Pose(SceneRenderer& scene, const glm::vec3& eye, const glm::vec3& forward, float zoom);
    void CollectDraws(std::vector<DrawItem>& out) const;

    bool TakeRush(glm::vec3& where, float& strength);

    size_t Animals() const { return animals_.size(); }
    size_t Performances() const { return performances_.size(); }

private:
    struct Group {
        int32_t kind = 0;
        int32_t limb = -1;
        uint32_t first = 0;
        uint32_t count = 0;
        float node = 0.0f;
        glm::vec3 hip{0.0f};
    };
    struct Rest {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec4 tangent;
    };
    struct Lod {
        std::vector<Group> groups;
        std::vector<Rest> rest;
        MeshData base;
    };
    struct Key {
        float gait = 0.0f;
        float idle = 0.0f;
        float flutter = 0.0f;
    };
    struct Node {
        glm::vec3 position;
        glm::vec3 side;
        glm::vec3 back;
    };
    struct Posed {
        std::unique_ptr<GpuMesh> owned;
        GpuMesh* mesh = nullptr;
        std::vector<glm::vec3> previous;
        float frame = -1.0e9f;
        bool moving = false;
        bool wanted = false;
    };
    struct Performance {
        uint32_t clock = 0;
        uint32_t start = 0;
        uint32_t emerge_keys = 0;
        std::vector<Key> keys;
        std::vector<Node> nodes;
        std::array<Posed, 2> posed;
    };
    struct Animal {
        uint32_t performance = 0;
        glm::mat4 world{1.0f};
        glm::vec3 centre{0.0f};
        glm::vec3 tint{1.0f};
        uint64_t source = 0;
        int lod = -1;
        bool close_up = false;
    };

    bool Locate(const Performance& p, float frame, size_t& a, size_t& b, float& t) const;
    void PoseMesh(SceneRenderer& scene, const Performance& p, Posed& out, const Lod& lod, float frame);

    uint32_t node_count_ = 0;
    uint32_t loop_keys_ = 0;
    uint32_t key_step_ = 1;
    std::array<Lod, 2> lods_;
    std::vector<Performance> performances_;
    std::vector<Animal> animals_;
    std::vector<Vertex> scratch_;
    std::array<float, 2> clock_{};
    glm::vec3 tint_{1.0f};
    bool visible_ = false;
    glm::vec3 rush_at_{0.0f};
    float rush_ = 0.0f;
};

}
