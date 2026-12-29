#include "game/concept_swarm.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <glm/gtc/matrix_access.hpp>

#include "engine/render/scene_renderer.h"

namespace pt::game {

namespace {

constexpr float kTau = 6.28318530718f;

class Reader {
public:
    explicit Reader(std::span<const uint8_t> data) : data_(data) {}
    template <class T>
    T Get() {
        T value{};
        if (at_ + sizeof(T) > data_.size()) {
            ok_ = false;
        } else {
            std::memcpy(&value, data_.data() + at_, sizeof(T));
            at_ += sizeof(T);
        }
        return value;
    }
    glm::vec3 Vec3() {
        const float x = Get<float>(), y = Get<float>(), z = Get<float>();
        return {x, y, z};
    }
    glm::vec3 Unit3() {
        const float x = Get<int16_t>(), y = Get<int16_t>(), z = Get<int16_t>();
        return glm::vec3(x, y, z) / 32767.0f;
    }
    bool Fits(uint64_t count, uint64_t size) const { return ok_ && count <= (data_.size() - at_) / size; }
    bool Ok() const { return ok_; }

private:
    std::span<const uint8_t> data_;
    size_t at_ = 0;
    bool ok_ = true;
};

glm::vec3 Unit(const glm::vec3& v, const glm::vec3& fallback) {
    const float len2 = glm::dot(v, v);
    return len2 > 1e-16f ? v * glm::inversesqrt(len2) : fallback;
}

}

bool ConceptSwarm::Load(std::span<const uint8_t> data, std::array<MeshData, 2> meshes, SceneRenderer& scene, uint64_t first_source,
                        std::string* error) {
    const auto fail = [&](const char* why) {
        if (error) *error = why;
        return false;
    };
    if (data.size() < 36 || std::memcmp(data.data(), "PTCEN001", 8) != 0) return fail("not a PTCEN001 file");
    Reader in(data.subspan(8));
    node_count_ = in.Get<uint32_t>();
    loop_keys_ = in.Get<uint32_t>();
    key_step_ = in.Get<uint32_t>();
    const uint32_t performance_count = in.Get<uint32_t>();
    const uint32_t animal_count = in.Get<uint32_t>();
    const uint32_t lod_count = in.Get<uint32_t>();
    in.Get<float>();
    if (node_count_ < 3 || node_count_ > 256 || loop_keys_ < 2 || key_step_ == 0 || lod_count != lods_.size() || performance_count > 4096 ||
        animal_count > 65536) {
        return fail("bad header");
    }
    for (size_t i = 0; i < lods_.size(); ++i) {
        Lod& lod = lods_[i];
        const uint32_t vertices = in.Get<uint32_t>();
        const uint32_t groups = in.Get<uint32_t>();
        if (vertices != meshes[i].vertices.size() || !in.Fits(groups, 32)) return fail("the model and the poses differ");
        lod.base = std::move(meshes[i]);
        for (uint32_t g = 0; g < groups; ++g) {
            Group group;
            group.kind = in.Get<int32_t>();
            group.limb = in.Get<int32_t>();
            group.first = in.Get<uint32_t>();
            group.count = in.Get<uint32_t>();
            group.node = in.Get<float>();
            group.hip = in.Vec3();
            if (group.first > vertices || group.count > vertices - group.first) return fail("bad vertex group");
            lod.groups.push_back(group);
        }
        if (!in.Fits(vertices, 40)) return fail("short vertex list");
        lod.rest.resize(vertices);
        for (Rest& r : lod.rest) {
            r.position = in.Vec3();
            r.normal = in.Vec3();
            r.tangent = glm::vec4(in.Vec3(), 0.0f);
            r.tangent.w = in.Get<float>();
        }
    }
    performances_.resize(performance_count);
    for (Performance& p : performances_) {
        p.clock = std::min(in.Get<uint32_t>(), 1u);
        p.start = in.Get<uint32_t>();
        p.emerge_keys = in.Get<uint32_t>();
        const glm::vec3 lo = in.Vec3(), hi = in.Vec3();
        const uint64_t keys = uint64_t{p.emerge_keys} + loop_keys_ + 1;
        if (p.emerge_keys < 1 || !in.Fits(keys, 12 + uint64_t{node_count_} * 24)) return fail("short performance");
        p.keys.resize(keys);
        p.nodes.resize(keys * node_count_);
        for (size_t k = 0; k < keys; ++k) {
            p.keys[k].gait = in.Get<float>();
            p.keys[k].idle = in.Get<float>();
            p.keys[k].flutter = in.Get<float>();
            Node* row = &p.nodes[k * node_count_];
            for (uint32_t n = 0; n < node_count_; ++n) row[n].position = in.Vec3();
            for (uint32_t n = 0; n < node_count_; ++n) {
                row[n].side = in.Unit3();
                row[n].back = in.Unit3();
            }
        }
        for (size_t i = 0; i < lods_.size(); ++i) {
            MeshData& base = lods_[i].base;
            base.bounds_min = lo;
            base.bounds_max = hi;
            p.posed[i].owned = scene.Upload(base);
            p.posed[i].mesh = p.posed[i].owned.get();
            if (!p.posed[i].mesh) return fail("no video memory for the meshes");
        }
    }
    if (!in.Fits(animal_count, 64)) return fail("short animal list");
    animals_.resize(animal_count);
    for (Animal& a : animals_) {
        a.performance = in.Get<uint32_t>();
        const glm::vec3 x = in.Vec3(), y = in.Vec3(), z = in.Vec3(), at = in.Vec3();
        a.tint = in.Vec3();
        if (a.performance >= performances_.size()) return fail("bad animal");
        a.world = glm::mat4(glm::vec4(x, 0.0f), glm::vec4(y, 0.0f), glm::vec4(z, 0.0f), glm::vec4(at, 1.0f));
        const GpuMesh& mesh = *performances_[a.performance].posed[0].mesh;
        a.centre = glm::vec3(a.world * glm::vec4((mesh.bounds_min + mesh.bounds_max) * 0.5f, 1.0f));
        a.source = first_source++;
    }
    if (!in.Ok()) return fail("short file");
    for (Performance& p : performances_) {
        for (size_t i = 0; i < lods_.size(); ++i) PoseMesh(scene, p, p.posed[i], lods_[i], static_cast<float>(p.start));
    }
    return true;
}

std::vector<std::unique_ptr<GpuMesh>> ConceptSwarm::TakeMeshes() {
    std::vector<std::unique_ptr<GpuMesh>> out;
    for (Performance& p : performances_) {
        for (Posed& posed : p.posed) {
            posed.mesh = nullptr;
            if (posed.owned) out.push_back(std::move(posed.owned));
        }
    }
    performances_.clear();
    animals_.clear();
    visible_ = false;
    return out;
}

void ConceptSwarm::SetClock(float door, float hall, const glm::vec3& tint) {
    clock_ = {door, hall};
    tint_ = tint;
    visible_ = true;
}

bool ConceptSwarm::Locate(const Performance& p, float frame, size_t& a, size_t& b, float& t) const {
    const float step = static_cast<float>(key_step_);
    const float local = (frame - static_cast<float>(p.start)) / step;
    if (local < 0.0f) return false;
    const float last = static_cast<float>(p.emerge_keys - 1);
    if (local < last) {
        a = static_cast<size_t>(local);
        b = a + 1;
        t = local - static_cast<float>(a);
        return true;
    }
    const float period = static_cast<float>(loop_keys_);
    float at = std::fmod(frame / step, period);
    if (at < 0.0f) at += period;
    const size_t k = std::min(static_cast<size_t>(at), static_cast<size_t>(loop_keys_ - 1));
    a = p.emerge_keys + k;
    b = a + 1;
    t = at - static_cast<float>(k);
    return true;
}

void ConceptSwarm::PoseMesh(SceneRenderer& scene, const Performance& p, Posed& out, const Lod& lod, float frame) {
    size_t a = 0, b = 0;
    float t = 0.0f;
    if (!Locate(p, frame, a, b, t)) return;
    const float moved = std::abs(frame - out.frame);
    if (moved < 1e-4f && !out.moving) return;
    std::array<Node, 256> spine;
    const Node* na = &p.nodes[a * node_count_];
    const Node* nb = &p.nodes[b * node_count_];
    for (uint32_t n = 0; n < node_count_; ++n) {
        spine[n].position = glm::mix(na[n].position, nb[n].position, t);
        spine[n].side = glm::mix(na[n].side, nb[n].side, t);
        spine[n].back = glm::mix(na[n].back, nb[n].back, t);
    }
    const float gait = glm::mix(p.keys[a].gait, p.keys[b].gait, t);
    const float idle = glm::mix(p.keys[a].idle, p.keys[b].idle, t);
    const float flutter = glm::mix(p.keys[a].flutter, p.keys[b].flutter, t);
    const int legs = 2 * static_cast<int>(node_count_ - 3);

    scratch_ = lod.base.vertices;
    const bool history = out.previous.size() == scratch_.size() && moved <= 3.0f;
    if (out.previous.size() != scratch_.size()) out.previous.resize(scratch_.size());
    for (const Group& g : lod.groups) {
        const float at = std::clamp(g.node, 0.0f, static_cast<float>(node_count_) - 1.001f);
        const size_t n = static_cast<size_t>(at);
        const float f = at - static_cast<float>(n);
        const glm::vec3 origin = glm::mix(spine[n].position, spine[n + 1].position, f);
        const glm::vec3 side = Unit(glm::mix(spine[n].side, spine[n + 1].side, f), {1, 0, 0});
        const glm::vec3 raw = glm::mix(spine[n].back, spine[n + 1].back, f);
        const glm::vec3 back = Unit(raw - side * glm::dot(raw, side), {0, 1, 0});
        glm::mat3 basis(side, back, glm::cross(side, back));
        glm::vec3 offset = origin;
        if (g.kind == 1) {
            offset += basis * g.hip;
            const float hand = g.limb % 2 ? 1.0f : -1.0f;
            float swing = 0.0f, lift = 0.0f;
            if (g.limb < legs) {
                const int k = g.limb / 2;
                const float step = gait + 0.78f * static_cast<float>(k) + (hand > 0.0f ? 0.5f * kTau : 0.0f);
                const float flick = idle + 1.37f * static_cast<float>(k) + (hand > 0.0f ? 1.9f : 0.0f);
                const float folded = 1.0f - glm::smoothstep(-0.004f, 0.020f, origin.z);
                swing = (0.27f * std::sin(step) + 0.62f * flutter * std::sin(flick)) * (1.0f - folded) - 1.02f * folded;
                lift = (0.20f * std::max(0.0f, std::cos(step)) + 0.44f * flutter * std::sin(flick * 0.5f + 1.1f * static_cast<float>(k))) *
                           (1.0f - folded) +
                       0.20f * folded;
            } else if (g.limb < legs + 2) {
                swing = 0.16f + 0.42f * std::sin(idle * 0.5f + hand * 0.9f) + 0.12f * std::sin(idle * 1.5f + hand);
                lift = 0.30f * std::sin(idle * 0.5f + 1.7f * hand + 0.8f);
            } else {
                swing = 0.10f * std::sin(idle * 0.5f + 0.4f);
            }
            const float cs = std::cos(swing), sn = std::sin(swing) * hand;
            const float cl = std::cos(lift), sl = std::sin(lift) * hand;
            const glm::mat3 raise(glm::vec3(cl, sl, 0.0f), glm::vec3(-sl, cl, 0.0f), glm::vec3(0, 0, 1));
            const glm::mat3 turn(glm::vec3(cs, 0.0f, sn), glm::vec3(0, 1, 0), glm::vec3(-sn, 0.0f, cs));
            basis = basis * turn * raise;
        }
        for (uint32_t i = g.first, end = g.first + g.count; i < end; ++i) {
            const Rest& r = lod.rest[i];
            Vertex& v = scratch_[i];
            v.position = offset + basis * r.position;
            v.normal = basis * r.normal;
            v.tangent = glm::vec4(basis * glm::vec3(r.tangent), r.tangent.w);
            v.color = history ? glm::vec4(out.previous[i], 1.0f) : glm::vec4(v.position, 0.0f);
            out.previous[i] = v.position;
        }
    }
    if (scene.UpdateMeshVertices(*out.mesh, scratch_.data(), scratch_.size())) {
        out.frame = frame;
        out.moving = history && moved >= 1e-4f;
    }
}

void ConceptSwarm::Pose(SceneRenderer& scene, const glm::vec3& eye, const glm::vec3& forward, float zoom) {
    if (!visible_) return;
    for (Performance& p : performances_) p.posed[0].wanted = p.posed[1].wanted = false;
    const float close = 2.5f + 2.2f * zoom;
    for (Animal& a : animals_) {
        const Performance& p = performances_[a.performance];
        a.lod = -1;
        if (clock_[p.clock] < static_cast<float>(p.start)) continue;
        const glm::vec3 to = a.centre - eye;
        if (glm::dot(to, forward) < -1.35f) continue;
        const float d = glm::length(to);
        a.close_up = d < (a.close_up ? close + 0.25f : close);
        a.lod = a.close_up ? 0 : 1;
        performances_[a.performance].posed[a.lod].wanted = true;
    }
    for (Performance& p : performances_) {
        for (size_t i = 0; i < lods_.size(); ++i) {
            if (p.posed[i].wanted) {
                PoseMesh(scene, p, p.posed[i], lods_[i], clock_[p.clock]);
            } else {
                p.posed[i].frame = -1.0e9f;
            }
        }
    }
    rush_ = 0.0f;
    float best = 1.9f * 1.9f;
    for (const Animal& a : animals_) {
        if (!a.close_up || a.lod != 0) continue;
        const Performance& p = performances_[a.performance];
        size_t k0 = 0, k1 = 0;
        float t = 0.0f;
        if (!Locate(p, clock_[p.clock], k0, k1, t)) continue;
        const float speed = std::abs(p.keys[k1].gait - p.keys[k0].gait);
        if (speed < 0.85f) continue;
        const glm::vec3 head(a.world * glm::vec4(p.nodes[k0 * node_count_].position, 1.0f));
        const glm::vec3 to = head - eye;
        const float d2 = glm::dot(to, to);
        if (d2 < best) {
            best = d2;
            rush_at_ = head;
            rush_ = std::min(1.0f, speed * 0.6f);
        }
    }
}

bool ConceptSwarm::TakeRush(glm::vec3& where, float& strength) {
    if (!visible_ || rush_ <= 0.0f) return false;
    where = rush_at_;
    strength = rush_;
    rush_ = 0.0f;
    return true;
}

void ConceptSwarm::CollectDraws(std::vector<DrawItem>& out) const {
    if (!visible_) return;
    for (const Animal& a : animals_) {
        if (a.lod < 0) continue;
        DrawItem item;
        item.mesh = performances_[a.performance].posed[a.lod].mesh;
        item.transform = a.world;
        item.tint = glm::vec4(tint_ * a.tint, 1.0f);
        item.source = a.source;
        item.low_shadowless = true;
        out.push_back(item);
    }
}

}
