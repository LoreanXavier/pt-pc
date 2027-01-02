#include "game/ui/forest_sound.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <fstream>
#include <iterator>
#include <random>
#include <string>

#include "engine/audio/sound_package.h"
#include "engine/audio/wem.h"
#include "engine/core/log.h"
#include "engine/core/resource_path.h"
#include "engine/fs/vfs.h"
#include "game/game.h"
#include "game/lisa_date/lisa_date_audio.h"

namespace pt::game {

namespace {

constexpr uint32_t kRate = 48000;
constexpr double kPi = 3.14159265358979323846;

constexpr const char* kDroneStream = "/Assets/sh/demo/demo_stream/gc_p02_100.fsm";
constexpr double kDroneFrom = 18.4;
constexpr double kDroneTo = 29.75;
constexpr uint32_t kWindow = 32768;
constexpr uint32_t kHop = kWindow / 4;
constexpr uint32_t kHops = 160;
constexpr int kFrames = 48;
constexpr int kAround = 5;

constexpr std::array<float, 27> kOpenTone = {-23, 1, 13, 16, 6, 6, 10, 9, 6, 5, 3, 8, 11, 12, 7, 16, 16, 16, 15, 15, 12, 8, 5, 7, 5, -2, -10};
constexpr std::array<float, 27> kCalmTone = {-36, -25, -13, -12, -18, -3, 5, 6, 4, 9, 2, 2, -9, -16, -14, -14, -16, -20, -26, -32, -40, -40, -40, -40, -40, -40, -40};

constexpr uint32_t kVoices[4] = {1055384029u, 439642305u, 287562314u, 794368086u};
constexpr float kVoiceGain[4] = {0.80f, 0.50f, 0.50f, 0.75f};
constexpr float kEchoGain = 0.42f;
constexpr double kEchoSeconds = 5.0;

constexpr float kBirdGain = 0.14f;
constexpr float kLeafGain = 0.07f;
constexpr float kLevel = 0.6f;

using Complex = std::complex<float>;

void Transform(std::vector<Complex>& v, bool inverse) {
    const size_t n = v.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(v[i], v[j]);
    }
    static thread_local std::vector<Complex> turn;
    if (turn.size() != n / 2) {
        turn.resize(n / 2);
        for (size_t i = 0; i < n / 2; ++i) {
            const double a = -2.0 * kPi * static_cast<double>(i) / static_cast<double>(n);
            turn[i] = Complex(static_cast<float>(std::cos(a)), static_cast<float>(std::sin(a)));
        }
    }
    for (size_t length = 2; length <= n; length <<= 1) {
        const size_t half = length / 2, step = n / length;
        for (size_t i = 0; i < n; i += length) {
            for (size_t k = 0; k < half; ++k) {
                const Complex t = turn[k * step];
                const Complex w = v[i + k + half];
                const float c = t.real(), s = inverse ? -t.imag() : t.imag();
                const Complex x(w.real() * c - w.imag() * s, w.real() * s + w.imag() * c);
                v[i + k + half] = v[i + k] - x;
                v[i + k] += x;
            }
        }
    }
}

float ToneAt(const std::array<float, 27>& tone, double hertz) {
    const double at = std::clamp(3.0 * std::log2(std::max(hertz, 20.0) / 40.0), 0.0, 26.0);
    const int i = std::min(static_cast<int>(at), 25);
    const float f = static_cast<float>(at - i);
    return std::pow(10.0f, (tone[i] * (1.0f - f) + tone[i + 1] * f) / 20.0f);
}

}

struct ForestSound::Sounds {
    std::vector<int16_t> calm, open, birds, leaves;
    std::vector<float> voice[4];
    std::vector<Complex> echo[4];
    std::shared_ptr<const audio::Media> drone_file, voice_file[4];
    std::filesystem::path dir;
    std::string error;

    bool ReadOgg(const char* name, std::vector<int16_t>& out) const {
        std::ifstream file(dir / name, std::ios::binary);
        const std::vector<char> text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        LisaDatePcm pcm;
        if (text.empty() || !LisaDateDecodeOgg(std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size()), pcm) || pcm.channels != 2 || pcm.rate != kRate || pcm.samples.empty()) {
            LogWarn("forest: {} is missing or damaged, it is not heard", name);
            return false;
        }
        out = std::move(pcm.samples);
        return true;
    }

    bool MakeDrone(const std::atomic<bool>& stop) {
        const uint32_t channels = drone_file->Channels();
        const auto reader = drone_file->OpenReader();
        const uint32_t frames = static_cast<uint32_t>((kDroneTo - kDroneFrom) * kRate);
        if (!reader || channels < 2 || drone_file->SampleRate() != kRate || !reader->Seek(static_cast<uint64_t>(kDroneFrom * kRate))) return false;
        std::vector<Complex> source(frames);
        std::vector<float> block(size_t(4096) * channels);
        for (uint32_t at = 0; at < frames;) {
            const uint32_t got = reader->Read(block.data(), std::min(4096u, frames - at));
            if (!got) return false;
            for (uint32_t i = 0; i < got; ++i) source[at + i] = Complex(block[size_t(i) * channels], block[size_t(i) * channels + 1]);
            at += got;
            if (stop) return false;
        }
        std::vector<float> window(kWindow);
        for (uint32_t i = 0; i < kWindow; ++i) window[i] = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * kPi * i / kWindow));
        constexpr size_t kBins = kWindow / 2;
        std::vector<float> left(kBins * kFrames), right(kBins * kFrames);
        std::vector<Complex> between(kBins * kFrames), work(kWindow);
        for (int k = 0; k < kFrames; ++k) {
            const size_t from = size_t(k) * (frames - kWindow) / (kFrames - 1);
            for (uint32_t i = 0; i < kWindow; ++i) work[i] = source[from + i] * window[i];
            Transform(work, false);
            for (size_t b = 1; b < kBins; ++b) {
                const Complex p = work[b], q = std::conj(work[kWindow - b]);
                const Complex l = 0.5f * (p + q), r = Complex(0.0f, -0.5f) * (p - q);
                left[b * kFrames + k] = std::abs(l);
                right[b * kFrames + k] = std::abs(r);
                const Complex t = r * std::conj(l);
                const float size = std::abs(t);
                between[b * kFrames + k] = size > 1e-12f ? t / size : Complex(1.0f, 0.0f);
            }
            if (stop) return false;
        }
        const auto medians = [&](std::vector<float>& v) {
            float row[kFrames], some[2 * kAround + 1];
            for (size_t b = 1; b < kBins; ++b) {
                std::copy_n(&v[b * kFrames], kFrames, row);
                for (int k = 0; k < kFrames; ++k) {
                    const int a = std::max(0, k - kAround), e = std::min(kFrames, k + kAround + 1);
                    std::copy(row + a, row + e, some);
                    std::nth_element(some, some + (e - a) / 2, some + (e - a));
                    v[b * kFrames + k] = some[(e - a) / 2] * 1.15f;
                }
            }
        };
        medians(left);
        medians(right);
        if (stop) return false;
        std::mt19937 dice(7780);
        const size_t length = size_t(kHop) * kHops;
        for (int layer = 0; layer < 2; ++layer) {
            std::vector<float> gain(kBins);
            for (size_t b = 1; b < kBins; ++b) gain[b] = ToneAt(layer ? kOpenTone : kCalmTone, double(b) * kRate / kWindow) * (2.0f / 3.0f) / kWindow;
            std::vector<Complex> out(length);
            for (uint32_t h = 0; h < kHops; ++h) {
                const int k = static_cast<int>((0.5 - 0.5 * std::cos(2.0 * kPi * h / kHops)) * (kFrames - 1) + 0.5);
                work[0] = work[kBins] = Complex();
                for (size_t b = 1; b < kBins; ++b) {
                    const float angle = static_cast<float>(dice() >> 8) * static_cast<float>(2.0 * kPi / 16777216.0);
                    const Complex l = std::polar(left[b * kFrames + k] * gain[b], angle);
                    const Complex r = std::polar(right[b * kFrames + k] * gain[b], angle) * between[b * kFrames + k];
                    work[b] = l + Complex(-r.imag(), r.real());
                    work[kWindow - b] = std::conj(l) + Complex(r.imag(), r.real());
                }
                Transform(work, true);
                for (uint32_t i = 0; i < kWindow; ++i) out[(size_t(h) * kHop + i) % length] += work[i] * window[i];
                if (stop) return false;
            }
            std::vector<int16_t>& to = layer ? open : calm;
            to.resize(length * 2);
            for (size_t i = 0; i < length; ++i) {
                to[i * 2] = static_cast<int16_t>(std::clamp(out[i].real() * 32767.0f, -32767.0f, 32767.0f));
                to[i * 2 + 1] = static_cast<int16_t>(std::clamp(out[i].imag() * 32767.0f, -32767.0f, 32767.0f));
            }
        }
        return true;
    }

    void MakeEcho(int place) {
        const std::vector<float>& dry = voice[place];
        const size_t tail = static_cast<size_t>(kEchoSeconds * 0.9 * kRate);
        size_t n = 1;
        while (n < dry.size() + tail) n <<= 1;
        if (dry.empty() || n > (1u << 20)) return;
        std::mt19937 dice(1984u + static_cast<uint32_t>(place));
        std::normal_distribution<float> noise;
        std::vector<Complex> room(n), sound(n);
        for (size_t i = 0; i < tail; ++i) {
            const double t = static_cast<double>(i) / kRate;
            const float size = static_cast<float>(std::pow(10.0, -3.0 * t / kEchoSeconds) * std::min(1.0, t / 0.03) * std::min(1.0, (tail - i) / (0.3 * kRate)));
            room[i] = Complex(noise(dice), noise(dice)) * size;
        }
        for (size_t i = 0; i < dry.size(); ++i) sound[i] = dry[i];
        Transform(room, false);
        Transform(sound, false);
        double power = 0.0;
        for (size_t i = 0; i < n; ++i) {
            const double hertz = static_cast<double>(std::min(i, n - i)) * kRate / static_cast<double>(n);
            room[i] *= hertz < 150.0 ? 0.0f : static_cast<float>(1.0 / (1.0 + (hertz / 6000.0) * (hertz / 6000.0)));
            power += std::norm(room[i]);
        }
        const float scale = static_cast<float>(kEchoGain / std::sqrt(power / static_cast<double>(n) / 2.0) / static_cast<double>(n));
        for (size_t i = 0; i < n; ++i) sound[i] *= room[i] * scale;
        Transform(sound, true);
        sound.resize(dry.size() + tail);
        echo[place] = std::move(sound);
    }

    void Make(const std::atomic<bool>& stop) {
        ReadOgg("birds.ogg", birds);
        ReadOgg("leaves.ogg", leaves);
        if (!drone_file || !MakeDrone(stop)) {
            calm.clear();
            open.clear();
            if (!stop) LogWarn("forest: the game's {} could not be read, there is no drone", kDroneStream);
        }
        for (int i = 0; i < 4 && !stop; ++i) {
            if (!voice_file[i] || voice_file[i]->SampleRate() != kRate) continue;
            const uint32_t channels = voice_file[i]->Channels();
            const std::vector<float> all = voice_file[i]->DecodeAll();
            voice[i].resize(all.size() / std::max(channels, 1u));
            for (size_t k = 0; k < voice[i].size(); ++k) voice[i][k] = all[k * channels];
            MakeEcho(i);
        }
        drone_file.reset();
        for (auto& v : voice_file) v.reset();
        if (calm.empty() && birds.empty() && leaves.empty()) error = "none of its sounds could be read";
    }
};

namespace {

class ForestReader final : public audio::MediaReader {
public:
    ForestReader(std::shared_ptr<const ForestSound::Sounds> sounds, std::shared_ptr<const ForestSound::Control> control)
        : sounds_(std::move(sounds)), control_(std::move(control)), call_(control_->call.load()) {}

    uint32_t Read(float* out, uint32_t frames) override {
        const ForestSound::Sounds& s = *sounds_;
        const float light = control_->light.load(std::memory_order_relaxed);
        const float leaves = control_->leaves.load(std::memory_order_relaxed);
        const bool haunted = control_->haunted.load(std::memory_order_relaxed);
        if (const uint32_t call = control_->call.load(std::memory_order_acquire); call != call_) {
            call_ = call;
            Voice& v = voices_[call >> 16 & 1];
            v.place = static_cast<int>(call >> 8 & 3);
            v.at = 0;
            const float turn = static_cast<float>(call & 0xFF) / 255.0f * static_cast<float>(kPi / 2.0);
            v.left = std::cos(turn) * 1.414f * kVoiceGain[v.place];
            v.right = std::sin(turn) * 1.414f * kVoiceGain[v.place];
        }
        const auto slide = [](float& v, float target, float seconds) { v += (target - v) / (seconds * kRate); };
        constexpr float kShort = 1.0f / 32768.0f;
        for (uint32_t i = 0; i < frames; ++i, out += 2) {
            const uint64_t at = pos_ + i;
            slide(light_, light, 0.10f);
            slide(wind_, leaves, 0.25f);
            slide(open_, haunted ? 1.0f : 0.0f, 1.6f);
            slide(birds_, haunted ? 0.0f : 1.0f, 0.07f);
            float l = 0.0f, r = 0.0f;
            const auto add = [&](const std::vector<int16_t>& v, uint64_t frame, float gain) {
                l += static_cast<float>(v[frame * 2]) * kShort * gain;
                r += static_cast<float>(v[frame * 2 + 1]) * kShort * gain;
            };
            if (!s.calm.empty()) {
                const uint64_t k = at % (s.calm.size() / 2);
                add(s.calm, k, std::sqrt(std::max(0.0f, 1.0f - open_)));
                add(s.open, k, std::sqrt(open_));
            }
            if (!s.leaves.empty()) add(s.leaves, at % (s.leaves.size() / 2), kLeafGain * wind_ * (1.0f - 0.7f * open_));
            if (!s.birds.empty() && birds_ > 1e-4f) add(s.birds, at % (s.birds.size() / 2), kBirdGain * birds_);
            for (Voice& v : voices_) {
                if (v.place < 0) continue;
                const std::vector<float>& dry = s.voice[v.place];
                const std::vector<Complex>& echo = s.echo[v.place];
                if (v.at < dry.size()) {
                    l += dry[v.at] * v.left;
                    r += dry[v.at] * v.right;
                }
                if (v.at < echo.size()) {
                    l += echo[v.at].real();
                    r += echo[v.at].imag();
                }
                if (++v.at >= std::max(dry.size(), echo.size())) v.place = -1;
            }
            out[0] = l * light_ * kLevel;
            out[1] = r * light_ * kLevel;
        }
        pos_ += frames;
        return frames;
    }
    bool Seek(uint64_t frame) override {
        pos_ = frame;
        return true;
    }
    uint64_t Position() const override { return pos_; }

private:
    std::shared_ptr<const ForestSound::Sounds> sounds_;
    std::shared_ptr<const ForestSound::Control> control_;
    uint64_t pos_ = 0;
    uint32_t call_ = 0;
    struct Voice {
        int place = -1;
        size_t at = 0;
        float left = 0.0f, right = 0.0f;
    };
    Voice voices_[2];
    float light_ = 0.0f, wind_ = 0.0f, open_ = 0.0f, birds_ = 1.0f;
};

}

ForestSound::~ForestSound() {
    stop_ = true;
    if (worker_.joinable()) worker_.join();
}

void ForestSound::Prepare(Game& game) {
    if (sounds_ || failed_ || !game.Audio()) return;
    sounds_ = std::make_shared<Sounds>();
    sounds_->dir = ExecutableDir() / "forest";
    if (const auto bytes = game.GetVfs().ReadFile(kDroneStream)) {
        if (auto stream = audio::ExtractDemoStreamAudio(*bytes); stream && !stream->wem.empty()) {
            const auto storage = std::make_shared<const std::vector<uint8_t>>(std::move(stream->wem));
            std::string error;
            sounds_->drone_file = audio::Media::Create(0, storage, 0, storage->size(), &error);
        }
    }
    for (int i = 0; i < 4; ++i) {
        sounds_->voice_file[i] = game.Audio()->FindMedia(kVoices[i]);
        if (!sounds_->voice_file[i]) LogWarn("forest: no sound bank has her voice {}", kVoices[i]);
    }
    done_ = false;
    stop_ = false;
    worker_ = std::thread([this, sounds = sounds_] {
        sounds->Make(stop_);
        done_ = true;
    });
}

void ForestSound::Update(Game& game, float light, float gust) {
    if (!sounds_ || !done_) return;
    if (worker_.joinable()) {
        worker_.join();
        if (!sounds_->error.empty()) {
            LogWarn("forest: silent, {}", sounds_->error);
            sounds_.reset();
            failed_ = true;
            return;
        }
        LogInfo("forest: its sound is ready");
    }
    if (!control_) control_ = std::make_shared<Control>();
    control_->light.store(light, std::memory_order_relaxed);
    control_->leaves.store(std::clamp(gust, 0.0f, 2.0f), std::memory_order_relaxed);
    if (!playing_ && light > 0.0f) {
        constexpr uint64_t kFramesLong = uint64_t(kRate) * 3600 * 24;
        auto media = audio::Media::CreateGenerated(2, kRate, kFramesLong, [sounds = sounds_, control = control_]() -> std::unique_ptr<audio::MediaReader> {
            return std::make_unique<ForestReader>(sounds, control);
        });
        playing_ = game.Audio()->PlayMedia(std::move(media), nullptr);
        LogInfo("forest: its sound plays (playing id {})", playing_);
        if (!playing_) failed_ = true, sounds_.reset();
    }
}

void ForestSound::Ghost(int place, float pan) {
    if (!control_) return;
    control_->haunted.store(true, std::memory_order_relaxed);
    const uint32_t side = static_cast<uint32_t>(std::lround((std::clamp(pan, -1.0f, 1.0f) * 0.5f + 0.5f) * 255.0f));
    control_->call.store(++calls_ << 16 | static_cast<uint32_t>(place & 3) << 8 | side, std::memory_order_release);
    LogInfo("forest: her voice, place {}", static_cast<char>('a' + (place & 3)));
}

void ForestSound::Stop(Game& game, float fade_seconds) {
    if (playing_ && game.Audio()) game.Audio()->StopPlayingId(playing_, fade_seconds);
    playing_ = 0;
    control_.reset();
}

}
