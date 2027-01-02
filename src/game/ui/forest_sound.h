#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <thread>
#include <vector>

namespace pt::audio {
class Media;
}

namespace pt::game {

class Game;

class ForestSound {
public:
    ForestSound() = default;
    ~ForestSound();
    ForestSound(const ForestSound&) = delete;
    ForestSound& operator=(const ForestSound&) = delete;

    void Prepare(Game& game);
    void Update(Game& game, float light, float gust);
    void Ghost(int place, float pan);
    void Stop(Game& game, float fade_seconds);

    struct Sounds;
    struct Control {
        std::atomic<float> light{0.0f};
        std::atomic<float> leaves{0.0f};
        std::atomic<bool> haunted{false};
        std::atomic<uint32_t> call{0};
    };

private:
    std::shared_ptr<Sounds> sounds_;
    std::shared_ptr<Control> control_;
    std::thread worker_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> done_{false};
    bool failed_ = false;
    uint32_t playing_ = 0;
    uint32_t calls_ = 0;
};

}
