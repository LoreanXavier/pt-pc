#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

#include <zlib.h>

#include "engine/audio/wem.h"
#include "engine/platform/settings.h"
#include "game/concept_content.h"
#include "game/concept_loop.h"
#include "game/lisa_date/lisa_date_audio.h"
#include "game/loop_browser.h"
#include "game/save_data.h"

namespace {

int g_failures = 0;

void Check(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "FAIL: " << msg << "\n";
        ++g_failures;
    }
}

void TestAmbienceSeam() {
    using namespace pt::game;
    auto pcm = std::make_shared<LisaDatePcm>();
    pcm->rate = 1000;
    pcm->channels = 2;
    pcm->samples.resize(16000);
    for (size_t i = 500; i < 7500; ++i) {
        pcm->samples[2 * i] = 8192;
        pcm->samples[2 * i + 1] = -8192;
    }
    const auto loop = ConceptAmbienceLoop(pcm->rate, pcm->samples.size() / pcm->channels);
    Check(loop.Valid() && loop.a - loop.crossfade >= 500 && loop.b <= 7500, "splice excludes both ends");
    Check(ConceptAmbienceLoop(48000, 128).Valid() && !ConceptAmbienceLoop(48000, 0).Valid(), "short and empty clips");
    auto state = std::make_shared<LisaMusicState>();
    LisaMusicPlayer player(pcm, loop, state);
    float samples[2 * 193];
    bool continuous = true;
    for (int block = 0; block < 117; ++block) {
        continuous &= player.Render(samples, 193) == 193;
        if (block >= 3) {
            for (int i = 0; i < 386; i += 2) {
                continuous &= samples[i] > 0.24f && samples[i] < 0.36f && samples[i] == -samples[i + 1];
            }
        }
    }
    Check(continuous && state->seams.load() >= 3, "ambient stream survives repeated unaligned mixer blocks without a tail");

    auto level = std::make_shared<std::atomic<float>>(1.0f);
    auto source = LisaMusicMedia(pcm, loop, std::make_shared<LisaMusicState>());
    auto media = ConceptAmbienceGain(source, level);
    Check(media && media->Channels() == 2 && media->SampleRate() == 1000 && media->Frames() == source->Frames(),
          "ambient gain keeps the loop format and duration");
    auto reader = media->OpenReader();
    Check(reader->Seek(900), "ambience can be virtualized");
    level->store(0.0f);
    Check(reader->Read(samples, 193) == 193 && reader->Position() == 1093, "volume changes keep the playhead");
    bool smooth = samples[0] > 0.24f && samples[384] < 0.003f;
    for (int i = 2; i < 386; i += 2) {
        smooth &= samples[i] < samples[i - 2] && samples[i - 2] - samples[i] < 0.007f && samples[i] == -samples[i + 1];
    }
    Check(smooth, "ambient ramp is continuous and stereo-linked");
    level->store(0.8f);
    reader->Read(samples, 193);
    Check(samples[0] < 0.009f && samples[384] > 0.197f, "returning to the hall fades the same sound up");
    level->store(0.2f);
    Check(reader->Seek(18000) && reader->Read(samples, 3) == 3 && reader->Position() == 18003 &&
          samples[0] >= 0.049f && samples[0] < 0.072f, "restored virtual voice uses current gain across seams");
}

void TestFrameFov() {
    using pt::game::ConceptLoop;
    constexpr float source = 16.0f / 9.0f;
    for (float lens : {0.46f, 0.958f, 1.38f}) {
        Check(ConceptLoop::FrameFovY(lens, source) == lens, "16:9 preserves the native lens");
        Check(ConceptLoop::FrameFovY(lens, 0.0f) == lens, "No extent preserves the native lens");
        for (float aspect : {4.0f / 3.0f, source, 21.0f / 9.0f, ConceptLoop::kFrameAspect, 32.0f / 9.0f}) {
            float vfov = ConceptLoop::FrameFovY(lens, aspect);
            float active_width = aspect > ConceptLoop::kFrameAspect ? ConceptLoop::kFrameAspect : aspect;
            Check(std::abs(std::tan(0.5f * vfov) * active_width - std::tan(0.5f * lens) * source) < 1e-5f,
                  "Scene framing is stable across aspect ratios, including zoom");
        }
    }
}

void TestSaveCompatibility(const std::filesystem::path& tmp) {
    const auto dir = tmp / "save_compat";
    std::filesystem::create_directories(dir);

    pt::game::SaveStore store;
    store.SetDirectory(dir, "PT_Save_Data");
    pt::game::SaveFile out;
    out.progress.floor = "concept";
    out.progress.game_plus = true;
    out.progress.finishes = 3;
    out.progress.gameplus_announced = 3;
    out.progress.concept_seen = true;
    out.progress.concept_completed = true;
    Check(store.Save(out), "SaveStore::Save with concept flags");

    pt::game::SaveStore loader;
    loader.SetDirectory(dir, "PT_Save_Data");
    const auto loaded = loader.Load();
    Check(loaded.has_value(), "SaveStore::Load round-trip");
    if (loaded) {
        Check(loaded->progress.floor == "concept", "7-char floor name 'concept' preserved");
        Check(loaded->progress.game_plus, "game_plus preserved");
        Check(loaded->progress.finishes == 3, "finishes == 3 preserved");
        Check(loaded->progress.gameplus_announced == 3, "gameplus_announced == 3 preserved");
        Check(loaded->progress.concept_seen, "concept_seen bit 24 preserved");
        Check(loaded->progress.concept_completed, "concept_completed bit 25 preserved");
    }

    const auto old_dir = tmp / "save_old";
    std::filesystem::create_directories(old_dir);
    pt::game::SaveStore old_store;
    old_store.SetDirectory(old_dir, "PT_Save_Data");
    pt::game::SaveFile old_file;
    old_file.progress.floor = "f160";
    old_file.progress.game_plus = true;
    old_file.progress.finishes = 3;
    old_file.progress.gameplus_announced = 3;
    old_file.progress.concept_seen = false;
    old_file.progress.concept_completed = false;
    Check(old_store.Save(old_file), "SaveStore::Save old format");

    const auto loaded_old = old_store.Load();
    Check(loaded_old.has_value(), "Load old format");
    if (loaded_old) {
        Check(loaded_old->progress.floor == "f160", "old floor f160");
        Check(loaded_old->progress.finishes == 3, "old finishes == 3");
        Check(!loaded_old->progress.concept_seen, "old concept_seen is false");
        Check(!loaded_old->progress.concept_completed, "old concept_completed is false");
    }
}

void TestContentResolution(const std::filesystem::path& tmp) {
    const auto empty_dir = tmp / "empty_content";
    std::filesystem::create_directories(empty_dir);
    Check(!pt::game::ConceptContentReady(empty_dir), "empty dir is not ConceptContentReady");

    const auto valid_dir = tmp / "valid_content";
    std::filesystem::create_directories(valid_dir / "models");
    {
        std::ofstream f(valid_dir / "scene.json");
        f << "{\"version\":1}\n";
    }
    {
        std::ofstream f(valid_dir / "models" / "hallway_static.glb", std::ios::binary);
        f << "glTF";
    }
    Check(pt::game::ConceptContentReady(valid_dir), "dir with scene.json + hallway_static.glb is ready");

    Check(pt::game::ResolveConceptContentDir(valid_dir) == valid_dir, "an explicit folder comes first");
    const auto nonexistent = tmp / "definitely_missing_override";
    Check(pt::game::ResolveConceptContentDir(nonexistent) == nonexistent, "an explicit folder that is missing is kept");
    Check(!pt::game::ConceptContentReady(nonexistent), "a missing folder is not ready");
    Check(pt::game::ResolveConceptContentDir().filename() == "concept", "concept/ beside the game otherwise");
}

void TestLoopBrowserEntry() {
    Check(pt::game::kBrowseLoops.size() == 19, "kBrowseLoops has 19 entries");
    Check(pt::game::kBrowseLoops[pt::game::kBrowseEnding].floor == "ending", "kBrowseEnding unchanged");
    Check(pt::game::kBrowseLoops[pt::game::kBrowseStreet].floor == "street", "kBrowseStreet unchanged");
    Check(pt::game::kBrowseLoops[pt::game::kBrowseConcept].floor == "concept", "kBrowseConcept entry is concept");
    Check(pt::game::BrowseIndexOf("concept", 1) == pt::game::kBrowseConcept, "BrowseIndexOf('concept') == 18");
}

void TestAnimatedTangents() {
    pt::MeshData mesh;
    mesh.vertices.resize(5);
    for (auto& vertex : mesh.vertices) vertex.tangent = glm::vec4(1, 0, 0, -1);
    mesh.vertices[1].uv0 = glm::vec2(0, 0);
    mesh.vertices[2].uv0 = glm::vec2(1, 0);
    mesh.vertices[3].uv0 = glm::vec2(0, -1);
    mesh.vertices[4].uv0 = glm::vec2(0, 0);
    mesh.indices = {0, 0, 0, 0, 1, 2, 0, 3, 2};
    pt::SubMesh sub;
    sub.first_index = 3;
    sub.index_count = 6;
    sub.vertex_offset = 1;
    pt::game::VertexAnimCache vac;
    vac.vertex_count = 5;
    vac.frame_count = 2;
    for (int f = 0; f < 2; ++f) {
        const float a = f == 0 ? 1.0f : 0.0f;
        const float b = 1.0f - a;
        for (glm::vec2 xy : {glm::vec2(0), glm::vec2(0), glm::vec2(a, b), glm::vec2(-b, a), glm::vec2(0)}) {
            vac.frames.insert(vac.frames.end(), {xy.x, xy.y, 0, 0, 0, 1});
        }
    }
    std::vector<pt::Vertex> dst;
    vac.SampleFrame(1.0f, dst, mesh.vertices);
    Check(dst[1].tangent.x == 1.0f, "Unmarked material retains its original tangent");
    vac.AddTangentSubmesh(mesh, sub);
    Check(vac.tangent_faces.size() == 1, "Skip collapsed UV triangles and respect the submesh range");
    for (float t : {0.0f, 0.5f, 1.0f, 0.25f}) {
        vac.SampleFrame(t, dst, mesh.vertices);
        const glm::vec3 expected = glm::normalize(glm::vec3(1 - t, t, 0));
        for (size_t i = 1; i <= 3; ++i) {
            Check(glm::length(glm::vec3(dst[i].tangent) - expected) < 1e-5f,
                  "Tangent follows the interpolated UV direction");
            Check(dst[i].tangent.w == -1.0f, "Mirrored UV handedness is stable");
        }
        Check(dst[0].tangent.x == 1 && dst[4].tangent.x == 1, "Other vertices are unaffected");
    }
}

void TestSweptSurface(const std::filesystem::path& tmp) {
    const auto path = tmp / "section.vac";
    const auto write = [&](uint32_t width) {
        std::ofstream f(path, std::ios::binary);
        f.write("PTSWP001", 8);
        const uint32_t counts[] = {5, 2};
        const float header[] = {30, 60, -3, -3, -3, 3, 3, 3};
        const float profile[] = {1, 0, 0, 1,  0, 1, -1, 0,  -1, 0, 0, -1,  0, -1, 1, 0,  1, 0, 0, 1};
        const float pose[] = {
            0, 0, -1,  1, 0, 0,  0, 1, 0,  1, 0,
            0, 0,  1,  0, 2, 0, -1, 0, 0,  0, 1,
        };
        f.write(reinterpret_cast<const char*>(counts), sizeof(counts));
        f.write(reinterpret_cast<const char*>(header), sizeof(header));
        f.write(reinterpret_cast<const char*>(&width), sizeof(width));
        f.write(reinterpret_cast<const char*>(profile), sizeof(profile));
        f.write(reinterpret_cast<const char*>(pose), sizeof(pose));
    };
    pt::game::VertexAnimCache cache;
    std::vector<pt::Vertex> base(5), result;
    base.back().uv0.x = 1;
    write(5);
    Check(pt::game::LoadVertexAnimCache(path, cache) && cache.Valid(), "Load compressed ring poses");
    cache.SampleFrame(60.5f, result, base);
    Check(result.size() == 5 && glm::length(result[0].position - glm::vec3(.5f, 1, 0)) < 1e-6f,
          "Interpolate the plane and radius of the ring");
    Check(result[0].position == result[4].position && result[0].uv0.x != result[4].uv0.x,
          "Keep seam vertices coincident with independent UVs");
    for (const auto& v : result) {
        Check(std::abs(glm::length(v.normal) - 1) < 1e-5f &&
              std::abs(glm::dot(v.normal, glm::vec3(v.tangent))) < 1e-5f,
              "Swept surface normal and tangent follow the moving UV frame");
    }
    cache.SampleFrame(78.f, result, base);
    Check(result[0].normal.z > .999f && result[0].tangent.x < -.999f, "Clamped last pose and lip normal");
    std::filesystem::resize_file(path, std::filesystem::file_size(path) - 1);
    Check(!pt::game::LoadVertexAnimCache(path, cache) && !cache.Valid(), "Reject truncated sweeps");
    for (uint32_t width : {0u, 2u, 4u, 11u}) {
        write(width);
        Check(!pt::game::LoadVertexAnimCache(path, cache) && !cache.Valid(), "Reject partial/empty rings");
    }
}

void TestVertexAnimCache(const std::filesystem::path& tmp) {
    const auto vac_path = tmp / "test_anim.vac";
    {
        std::ofstream f(vac_path, std::ios::binary);
        const char magic[8] = {'P', 'T', 'V', 'A', 'C', '0', '0', '1'};
        f.write(magic, 8);
        const uint32_t vcount = 2;
        const uint32_t fcount = 2;
        const float fps = 29.97f;
        const float start_frame = 777.0f;
        const float bmin[3] = {-1.0f, -2.0f, -3.0f};
        const float bmax[3] = {4.0f, 5.0f, 6.0f};
        f.write(reinterpret_cast<const char*>(&vcount), 4);
        f.write(reinterpret_cast<const char*>(&fcount), 4);
        f.write(reinterpret_cast<const char*>(&fps), 4);
        f.write(reinterpret_cast<const char*>(&start_frame), 4);
        f.write(reinterpret_cast<const char*>(bmin), 12);
        f.write(reinterpret_cast<const char*>(bmax), 12);
        const float payload[24] = {
            0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
            1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
            0.0f, 2.0f, 0.0f, 0.0f, 0.0f, 1.0f,
            1.0f, 2.0f, 0.0f, 0.0f, 0.0f, 1.0f,
        };
        f.write(reinterpret_cast<const char*>(payload), sizeof(payload));
    }
    pt::game::VertexAnimCache vac;
    std::string err;
    Check(pt::game::LoadVertexAnimCache(vac_path, vac, &err), "LoadVertexAnimCache valid file");
    Check(vac.Valid(), "VertexAnimCache::Valid()");
    Check(vac.vertex_count == 2 && vac.frame_count == 2, "VertexAnimCache counts");
    Check(std::abs(vac.bounds_min.x - (-1.0f)) < 1e-5f && std::abs(vac.bounds_min.z - (-3.0f)) < 1e-5f &&
          std::abs(vac.bounds_max.x - 4.0f) < 1e-5f && std::abs(vac.bounds_max.z - 6.0f) < 1e-5f,
          "VertexAnimCache bounds_min/max axis order preserved");
    std::vector<pt::Vertex> base(2), dst;
    vac.SampleFrame(777.5f, dst, base);
    Check(dst.size() == 2, "SampleFrame output size");
    Check(std::abs(dst[0].position.y - 1.0f) < 1e-4f, "SampleFrame midpoint position interpolation");
    Check(std::abs(glm::length(dst[0].normal) - 1.0f) < 1e-4f, "SampleFrame interpolated normal unit length");

    std::filesystem::resize_file(vac_path, std::filesystem::file_size(vac_path) - 1);
    Check(!pt::game::LoadVertexAnimCache(vac_path, vac, &err) && !vac.Valid() && vac.frames.empty(),
          "Short payload clears the old pose without leaving a partial cache");
    {
        std::fstream f(vac_path, std::ios::binary | std::ios::out | std::ios::in);
        f.seekp(8);
        const uint32_t counts[] = {0x80000000u, 0x80000000u};
        f.write(reinterpret_cast<const char*>(counts), sizeof(counts));
    }
    Check(!pt::game::LoadVertexAnimCache(vac_path, vac, &err) && !vac.Valid(),
          "Invalid count product is rejected before payload allocation");
    std::filesystem::resize_file(vac_path, 24);
    Check(!pt::game::LoadVertexAnimCache(vac_path, vac, &err) && !vac.Valid(), "Short cache header");

}

template <typename T>
void Append(std::vector<uint8_t>& out, const T& value) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(&value);
    out.insert(out.end(), bytes, bytes + sizeof(T));
}

constexpr const char* kTestMesh = "/test.fmdl#0";

void SetTestMesh() {
    std::vector<pt::Vertex> mesh(2);
    mesh[0].position = {1.0f, 0.0f, 0.0f};
    mesh[0].normal = {0.0f, 1.0f, 0.0f};
    mesh[0].uv0 = {0.25f, 0.5f};
    mesh[0].weights = {255, 0, 0, 0};
    mesh[1].position = {0.0f, 2.0f, 0.0f};
    mesh[1].normal = {1.0f, 0.0f, 0.0f};
    mesh[1].uv0 = {0.5f, 0.75f};
    mesh[1].joints = {0, 1, 0, 0};
    mesh[1].weights = {100, 100, 0, 0};
    pt::game::SetConceptNative(kTestMesh, std::move(mesh));
}

std::vector<uint8_t> PackedAnimation(const char* native) {
    std::vector<uint8_t> parts;
    Append(parts, uint32_t{1});
    const std::string name = native;
    Append(parts, static_cast<uint32_t>(name.size()));
    parts.insert(parts.end(), name.begin(), name.end());
    for (const uint32_t v : {1u, 2u, 2u}) Append(parts, v);
    for (const uint16_t v : {uint16_t{0}, uint16_t{1}}) Append(parts, v);
    for (int frame = 0; frame < 2; ++frame) {
        for (int bone = 0; bone < 2; ++bone) {
            const float up = frame && bone ? 4.0f : 0.0f;
            for (const float v : {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, up, 0.0f, 0.0f, 1.0f, 0.0f}) Append(parts, v);
        }
    }

    const int values[2][3][5] = {{{10, 20, 30, 0, 0}, {0, 0, 0, 0, 0}, {-3, 0, 5, 0, 0}}, {{12, 20, 28, 0, 0}, {1, 0, 0, 0, 0}, {0, -2, 5, 0, 0}}};
    std::vector<uint8_t> block(2 * 3 * 10);
    for (int c = 0; c < 5; ++c) {
        for (int f = 0; f < 2; ++f) {
            for (int v = 0; v < 3; ++v) {
                const int before = f ? values[0][v][c] : v ? values[0][v - 1][c] : 0;
                const int d = values[f][v][c] - before;
                const auto z = static_cast<uint16_t>((d << 1) ^ (d >> 31));
                const size_t at = static_cast<size_t>((c * 2 * 2 + f) * 3 + v);
                block[at] = static_cast<uint8_t>(z);
                block[at + 6] = static_cast<uint8_t>(z >> 8);
            }
        }
    }
    const auto deflate = [](const std::vector<uint8_t>& raw) {
        uLongf size = compressBound(static_cast<uLong>(raw.size()));
        std::vector<uint8_t> out(size);
        compress(out.data(), &size, raw.data(), static_cast<uLong>(raw.size()));
        out.resize(size);
        return out;
    };
    const auto packed_parts = deflate(parts), packed_block = deflate(block);

    std::vector<uint8_t> file;
    for (const char c : {'P', 'T', 'V', 'A', 'C', '0', '0', '2'}) Append(file, c);
    Append(file, uint32_t{3});
    Append(file, uint32_t{2});
    for (const float v : {30.0f, 0.0f, -1.0f, -1.0f, -1.0f, 5.0f, 5.0f, 5.0f}) Append(file, v);
    for (const float v : {-1.0f, -2.0f, -3.0f, 0.1f}) Append(file, v);
    Append(file, uint32_t{32});
    Append(file, static_cast<uint32_t>(parts.size()));
    Append(file, static_cast<uint32_t>(packed_parts.size()));
    file.insert(file.end(), packed_parts.begin(), packed_parts.end());
    Append(file, static_cast<uint32_t>(packed_block.size()));
    file.insert(file.end(), packed_block.begin(), packed_block.end());
    return file;
}

void TestPackedAnimation(const std::filesystem::path& tmp) {
    const auto path = tmp / "packed.vac";
    const auto write = [&](const std::vector<uint8_t>& bytes) {
        std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    };
    SetTestMesh();
    const auto file = PackedAnimation(kTestMesh);
    write(file);
    pt::game::VertexAnimCache vac;
    std::string error;
    Check(pt::game::LoadVertexAnimCache(path, vac, &error) && vac.Valid(), "packed animation loads");
    if (vac.Valid()) {
        const auto is_at = [&](int frame, int vertex, glm::vec3 position, glm::vec3 normal) {
            const float* v = vac.frames.data() + (frame * 3 + vertex) * 6;
            return glm::length(glm::vec3(v[0], v[1], v[2]) - position) < 1e-4f && glm::length(glm::vec3(v[3], v[4], v[5]) - normal) < 1e-4f;
        };
        Check(is_at(0, 0, {0.0f, 0.0f, 0.0f}, {0, 0, 1}) && is_at(1, 0, {0.2f, 0.0f, -0.2f}, {0, 0, 1}), "a vertex of its own");
        Check(is_at(0, 1, {1.0f, 0.0f, 0.0f}, {0, 1, 0}) && is_at(1, 1, {1.1f, 0.0f, 0.0f}, {0, 1, 0}), "a vertex on the game's under one bone");
        Check(is_at(0, 2, {-0.3f, 2.0f, 0.5f}, {1, 0, 0}) && is_at(1, 2, {0.0f, 3.8f, 0.5f}, {1, 0, 0}), "a vertex on the game's between two bones");
    }

    write(PackedAnimation("/not_in_this_copy.fmdl#0"));
    Check(!pt::game::LoadVertexAnimCache(path, vac, &error) && !vac.Valid(), "an animation on a mesh the copy does not have");
    for (const size_t size : {file.size() - 1, size_t{100}, size_t{60}}) {
        write({file.begin(), file.begin() + static_cast<std::ptrdiff_t>(size)});
        Check(!pt::game::LoadVertexAnimCache(path, vac, &error) && !vac.Valid(), "a packed animation cut short");
    }
    auto damaged = file;
    damaged[damaged.size() - 6] ^= 0x55;
    write(damaged);
    Check(!pt::game::LoadVertexAnimCache(path, vac, &error) && !vac.Valid(), "a damaged packed animation");
}

std::vector<uint8_t> RestorableModel(const char* native) {
    std::vector<uint8_t> bin;
    for (const float v : {0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}) Append(bin, v);
    for (int i = 0; i < 6; ++i) Append(bin, 0.0f);
    for (int i = 0; i < 4; ++i) Append(bin, 0.0f);
    for (const uint16_t v : {uint16_t{0}, uint16_t{1}}) Append(bin, v);
    for (const float v : {1.0f, 0.0f, 0.0f, 3.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f}) Append(bin, v);
    std::string doc = std::string(R"({"buffers":[{"byteLength":144}],"bufferViews":[{"byteOffset":0,"byteLength":24},{"byteOffset":24,"byteLength":24},)") +
        R"({"byteOffset":48,"byteLength":16},{"byteOffset":64,"byteLength":4},{"byteOffset":68,"byteLength":48},{"byteOffset":116,"byteLength":24},)" +
        R"({"byteOffset":140,"byteLength":4}],"accessors":[{"bufferView":0,"componentType":5126,"count":2,"type":"VEC3"},)" +
        R"({"bufferView":1,"componentType":5126,"count":2,"type":"VEC3"},{"bufferView":2,"componentType":5126,"count":2,"type":"VEC2"}],)" +
        R"("extras":{"pt_restore":{"meshes":[{"native":")" + native + R"(","position":0,"normal":1,"uv":2,"uv_matrix":[2,0,0,0,1,0.125],"map":3,"matrices":4}],)" +
        R"("pictures":[{"width":2,"height":1,"channels":3,"weights":[0,0,0,0,0,10,0,0,0,0,0,20,0,0,0,0,0,30],"delta_channels":[],"view":5}],)" +
        R"("files":[{"name":"shared.jpg","view":6}]}}})";
    doc.resize((doc.size() + 3) / 4 * 4, ' ');
    std::vector<uint8_t> glb;
    for (const size_t v : {size_t{0x46546C67}, size_t{2}, 28 + doc.size() + bin.size(), doc.size(), size_t{0x4E4F534A}}) Append(glb, static_cast<uint32_t>(v));
    glb.insert(glb.end(), doc.begin(), doc.end());
    Append(glb, static_cast<uint32_t>(bin.size()));
    Append(glb, uint32_t{0x004E4942});
    glb.insert(glb.end(), bin.begin(), bin.end());
    return glb;
}

void TestRestoredModel(const std::filesystem::path& tmp) {
    SetTestMesh();
    std::string error;
    const auto stored = RestorableModel(kTestMesh);
    auto glb = stored;
    Check(!pt::game::RestoreConceptModel(glb, tmp, &error), "a model without its shared picture");
    std::ofstream(tmp / "shared.jpg", std::ios::binary) << "abcd";
    glb = stored;
    Check(pt::game::RestoreConceptModel(glb, tmp, &error), "a model is restored");
    if (glb.size() == stored.size() + 28) {
        const uint8_t* bin = glb.data() + glb.size() - 144;
        float v[16];
        std::memcpy(v, bin, sizeof(v));
        const float expected[16] = {4.5f, 0, 0, 3, 2, 0, 0, 1, 0, 1, 0, 0, 0.5f, 0.625f, 1.0f, 0.875f};
        bool same = true;
        for (int i = 0; i < 16; ++i) same &= std::abs(v[i] - expected[i]) < 1e-5f;
        Check(same, "its vertices are the game's, moved, plus what they are off by");
        Check(bin[116 + 2] == 2 && bin[116 + 12] == 2 && bin[116 + 18] == 30 && bin[116 + 19] == 20 && bin[116 + 20] == 10, "its picture");
        Check(std::memcmp(bin + 140, "abcd", 4) == 0, "its shared picture");
        uint32_t size = 0;
        std::memcpy(&size, glb.data() + 8, sizeof(size));
        Check(size == glb.size(), "the length in its header");
    } else {
        Check(false, "the restored model's size");
    }

    glb = RestorableModel("/not_in_this_copy.fmdl#0");
    Check(!pt::game::RestoreConceptModel(glb, tmp, &error), "a model on a mesh the copy does not have");
    glb = {stored.begin(), stored.begin() + 200};
    Check(!pt::game::RestoreConceptModel(glb, tmp, &error), "a model cut short");
}

}

int main() {
    const auto tmp = std::filesystem::temp_directory_path() / "pt_concept_loop_test";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    std::filesystem::create_directories(tmp, ec);

    TestAmbienceSeam();
    TestFrameFov();
    TestSaveCompatibility(tmp);
    TestContentResolution(tmp);
    TestLoopBrowserEntry();
    TestVertexAnimCache(tmp);
    TestPackedAnimation(tmp);
    TestRestoredModel(tmp);
    TestSweptSurface(tmp);
    TestAnimatedTangents();

    std::filesystem::remove_all(tmp, ec);
    if (g_failures == 0) {
        std::cout << "pt_concept_loop_test: ALL PASSED\n";
        return 0;
    }
    std::cerr << "pt_concept_loop_test: " << g_failures << " FAILED\n";
    return 1;
}
