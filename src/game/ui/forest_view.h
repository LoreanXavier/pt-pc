#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include <glm/glm.hpp>

#include "engine/ui/ui_batch.h"
#include "game/ui/uif_view.h"

namespace pt {
class TextureManager;
class Renderer;
}

namespace pt::game {

struct ForestPack;
struct ForestImages;

class ForestView {
public:
    enum class Scene { Title, Menu };

    ForestView();
    ~ForestView();
    ForestView(const ForestView&) = delete;
    ForestView& operator=(const ForestView&) = delete;

    void Init(Renderer& renderer, TextureManager& textures);
    void SetGameDir(const std::filesystem::path& dir) { game_dir_ = dir; }
    void Load(Scene scene);
    bool Loading() const { return worker_.joinable(); }
    bool Ready() const { return ready_; }
    bool Failed() const { return failed_; }
    void Release();
    void Update(float dt);
    void StartGhost(uint32_t seed);
    int TakeCall(float& pan);
    float Gust() const;

    void DrawTitle(ui::UiBatch& batch, const UiCanvas& canvas, float alpha);
    void DrawMenu(ui::UiBatch& batch, const UiCanvas& canvas, float light, float alpha);

    void Hold(float seconds) { hold_ = seconds; }

    static constexpr float kRound = 26.0f;

private:
    struct Springs {
        std::vector<int> delay, which, offset;
        std::vector<float> pull, drag, mix, mean, place, speed, before, now;
        void Set(const std::vector<float>& rows);
        void Step(const ForestPack& pack, int step);
    };
    struct Light;

    void Step();
    void Shown(const Springs& s, float between, std::vector<float>& out) const;
    void DrawForest(ui::UiBatch& batch, glm::vec2 origin, float scale, const Light& light, float alpha, float grain);
    void DrawGhost(ui::UiBatch& batch, glm::vec2 origin, float scale, const Light& light, float alpha);
    uint32_t Upload(const std::string& name, const ForestImages& images, int which);

    Renderer* renderer_ = nullptr;
    TextureManager* textures_ = nullptr;
    std::filesystem::path game_dir_;
    std::shared_ptr<const ForestPack> pack_;
    std::unique_ptr<ForestImages> images_;
    std::thread worker_;
    std::atomic<bool> done_{false};
    std::atomic<bool> stop_{false};
    Scene scene_ = Scene::Title;
    bool ready_ = false;
    bool failed_ = false;
    size_t uploaded_ = 0;
    std::vector<uint32_t> made_;
    uint32_t texture_[12] = {};

    Springs branch_, small_, group_, bend_, tip_;
    std::vector<float> v_branch_, v_small_, v_group_, v_bend_, v_tip_;
    int step_ = 0;
    float rest_ = 0.0f;
    float time_ = 0.0f;
    float wind_ = 0.0f;
    float hold_ = -1.0f;
    std::vector<ui::UiVertex> grid_, add_, over_, strip_;

    struct Visit {
        int place = 0;
        float at = 0.0f;
        float length = 0.0f;
        bool called = false;
    };
    std::vector<Visit> visits_;
    bool ghost_ = false;
    float ghost_time_ = 0.0f;
    std::mt19937 dice_;
    void PlanVisits();
};

}
