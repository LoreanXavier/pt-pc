#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "engine/physics/collision_world.h"
#include "engine/render/camera.h"
#include "engine/render/mesh.h"
#include "engine/render/scene_lighting.h"
#include "engine/render/scene_renderer.h"
#include "game/concept_swarm.h"
#include "game/stage_manager.h"

namespace pt {
namespace audio {
class Media;
}
class ModelCache;
class Vfs;
struct InputState;
}

namespace pt::game {

class Game;
struct LisaMusicLoop;

LisaMusicLoop ConceptAmbienceLoop(uint32_t rate, uint64_t frames);
std::shared_ptr<const audio::Media> ConceptAmbienceGain(std::shared_ptr<const audio::Media> source,
                                                      std::shared_ptr<const std::atomic<float>> target);

std::filesystem::path ResolveConceptContentDir(const std::filesystem::path& explicit_override = {});
bool ConceptContentReady(const std::filesystem::path& content_dir);

struct VertexAnimCache {
    uint32_t vertex_count = 0;
    uint32_t frame_count = 0;
    float fps = 29.97f;
    float start_frame = 0.0f;
    glm::vec3 bounds_min{0.0f};
    glm::vec3 bounds_max{0.0f};
    std::vector<float> frames;
    static constexpr size_t kRingFloats = 11;
    uint32_t ring_width = 0;
    std::vector<glm::vec4> profile;

    bool Valid() const {
        if (!vertex_count || !frame_count) return false;
        if (ring_width && (ring_width < 4 || vertex_count % ring_width || profile.size() != vertex_count))
            return false;
        const size_t stride = ring_width ? (vertex_count / ring_width) * kRingFloats
                                         : static_cast<size_t>(vertex_count) * 6u;
        return frames.size() / stride == frame_count && frames.size() % stride == 0;
    }
    struct TangentFace {
        uint32_t a, b, c;
        float b_weight, c_weight;
    };
    std::vector<TangentFace> tangent_faces;
    std::vector<uint8_t> tangent_mask;
    void AddTangentSubmesh(const MeshData& mesh, const SubMesh& sub);

    void SampleFrame(float frame, std::vector<Vertex>& dst, const std::vector<Vertex>& base) const;
};

bool LoadVertexAnimCache(const std::filesystem::path& path, VertexAnimCache& out, std::string* error = nullptr);

struct RigidPartAnim {
    std::string name;
    const GpuMesh* mesh = nullptr;
    float fps = 29.97f;
    float start_frame = 0.0f;
    std::vector<glm::vec3> positions;
    std::vector<glm::quat> rotations;
    std::vector<glm::vec3> scales;
    uint64_t source_id = 0;

    uint32_t FrameCount() const { return static_cast<uint32_t>(positions.size()); }
    glm::mat4 SampleTransform(float frame) const;
};

class ConceptLoop {
public:
    static constexpr float kFrameAspect = 640.0f / 272.0f;
    static float FrameFovY(float fov_y, float display_aspect);

    ConceptLoop(Game& game, Vfs& vfs, ModelCache& models);
    ~ConceptLoop();

    void SetContentDir(std::filesystem::path dir) { content_dir_ = std::move(dir); }
    const std::filesystem::path& ContentDir() const { return content_dir_; }
    bool Available() const { return ConceptContentReady(content_dir_); }

    void BeginAsyncPreload();
    bool StepAsyncPreload(double budget_ms = 8.0);
    void CancelAsyncPreload();
    bool Loading() const { return preload_ != nullptr; }
    void FlushDeferredMeshes();

    bool Start(bool from_ng3_door);
    void Stop();
    void Update(float dt, const InputState& input);

    bool Active() const { return active_; }
    bool Finished() const { return finished_; }
    bool FromNg3Door() const { return from_ng3_door_; }
    float Elapsed() const { return elapsed_; }

    void CollectDraws(std::vector<DrawItem>& out) const;
    void ApplyLighting(SceneLighting& out) const;
    const CollisionWorld& Collision() const { return end_set_active_ ? end_collision_ : collision_; }
    const std::vector<SurfaceTriangle>& Surfaces() const { return surfaces_; }

    bool LoadProp(std::string_view name, const std::string& path, const std::string& vac_rel_path = {});
    void SetPropVisible(std::string_view name, bool visible);
    void SetPropTransform(std::string_view name, glm::vec3 pos, glm::vec3 rot_deg, glm::vec3 scale);
    void SetPropMatrix(std::string_view name, const glm::mat4& world);
    void SetPropTint(std::string_view name, glm::vec4 tint);
    void SetToyPower(float power);
    ConceptSwarm& Swarm() { return swarm_; }
    void SetPropMaterialScale(std::string_view name, std::string_view material_prefix, float scale);
    void SetPropAnimFrame(std::string_view name, float frame);
    void SetPropAnimPlayback(std::string_view name, bool playing, float speed, bool loop);
    bool GetPropAnimInfo(std::string_view name, uint32_t& frame_count, float& fps, float& start_frame, float& current_frame) const;
    bool GetConceptFlag(std::string_view name) const;
    void SetConceptFlag(std::string_view name, bool enabled);
    void SetLight(std::string_view name, bool enabled, float intensity, glm::vec3 color);
    void SetLightPos(std::string_view name, glm::vec3 pos);
    void SetLightAim(std::string_view name, glm::vec3 dir, float umbra_deg, float penumbra_deg, float outer_range);
    void SetLightScales(std::string_view name, float specular, float diffuse);
    void SetLook(std::string_view preset, float blend);
    void SetAtmosphere(float density, glm::vec3 fog_color, float fog_near, float fog_far, glm::vec3 black_lift);
    void SetGrade(glm::vec3 color_scale, float exposure_ev, float start_slope, float end_slope,
                  glm::vec3 ambient_sh, float grain_strength, bool pinned_exposure);
    void SetBloom(float weight, float extraction, float size);
    void SetDof(bool enabled, float focus_dist, float aperture, float focal_length, bool near_disable, float near_limit = 0.0f);
    void SetDofFocusTarget(bool enabled, glm::vec3 target);
    bool HasDofFocusTarget() const { return dof_focus_target_enabled_; }
    void SetAirDust(bool on) { air_dust_ = on; }
    bool AirDust() const { return air_dust_; }
    glm::vec3 DofFocusTarget() const { return dof_focus_target_; }
    void SetMotionBlur(float shutter_speed);
    void SetGiBoost(float boost);
    void SetLens(float ca_px, float vignette, float softness, float smear_px = 0.0f, float smear_angle_deg = 0.0f);
    void SetFilmicGrade(float saturation, float contrast, float highlight_roll, float mid_gamma,
                        glm::vec3 shadow_tint, glm::vec3 highlight_tint, glm::vec3 lift);
    void SetBurntWhite(float amount) { filmic_burnt_ = glm::clamp(amount, 0.0f, 1.0f); }
    void SetHaze(float scatter, float anisotropy, float height_falloff, float max_dist, float base_y, glm::vec3 tint);
    void SetVolSmoke(float density, glm::vec3 center, glm::vec3 extents, float height_falloff, float floor_y,
                     glm::vec3 albedo, float ambient, float light_gain, float noise_scale, float phase);
    void SetPuff(int slot, glm::vec3 center, float radius, glm::vec3 light, float wisp);
    void ClearPuffs() { puffs_.clear(); }
    void SetChaseRunning(bool on) { chase_running_ = on; }
    bool ChaseRunning() const { return chase_running_; }
    void SetCameraShake(float intensity, float duration);
    void SetCameraTremble(float amount) { tremble_target_ = amount > 0.0f ? amount : 0.0f; }
    void SetTitleOverlay(std::string_view line1, std::string_view line2, float alpha, float ghost_spread, float title_frame = 0.0f);
    bool SampleFig1cPose(int frame, std::array<float, 16>& out) const;
    bool SampleFig1cBall(int frame, glm::vec3& out) const;
    bool SampleFig1cKeyEnergy(int frame, float& out) const;
    bool SampleShot1cDoorAngle(int frame, float& out) const;
    uint32_t PlayAudio(std::string_view name, const glm::vec3* pos, float volume, bool loop, std::string_view donor_event);
    void SetAmbienceGain(uint32_t handle, float gain);
    void StopAudio(uint32_t handle, float fade_seconds);
    void RequestFinish();

    bool LoadEndSet(const std::string& glb_rel_path);
    bool ReloadMainScene();
    bool SetCollisionOwnerActive(std::string_view owner_name, bool active);
    void WarpPlayer(glm::vec3 pos, float yaw_deg, float pitch_deg);
    std::optional<std::string> ReadConceptFile(const std::string& rel_path) const;
    bool ConsumeDebugKey(std::string_view name);
    bool TriggerLisaJumpscare();
    bool IsLisaJumpscarePlaying() const;
    bool EndSetActive() const { return end_set_active_; }
    void SetBigZoom(bool enabled, float target = 2.0f, float lean = 0.0f) {
        big_zoom_ = enabled;
        big_zoom_target_ = target;
        lean_zoom_ = lean;
    }

    bool ForceState(std::string_view state, float time);
    void SetCameraOverride(const Camera& cam);
    void ClearCameraOverride() { camera_override_.reset(); }
    const std::optional<Camera>& CameraOverride() const { return camera_override_; }
    std::optional<glm::vec3> Marker(std::string_view name) const {
        if (auto it = markers_.find(std::string(name)); it != markers_.end()) return it->second;
        return std::nullopt;
    }

    glm::vec3 ShakeOffset() const { return shake_offset_; }
    float ShakeRoll() const { return shake_roll_; }
    float TrembleYaw() const { return tremble_yaw_; }
    float TremblePitch() const { return tremble_pitch_; }

    struct TitleOverlay {
        std::string line1;
        std::string line2;
        float alpha = 0.0f;
        float ghost_spread = 0.0f;
        float title_frame = 0.0f;
    };
    const TitleOverlay& Overlay() const { return overlay_; }
    uint32_t TitleAtlasTexture() const { return title_atlas_tex_; }

private:
    struct PropInstance {
        std::string name;
        std::string manifest_path;
        const GpuMesh* mesh = nullptr;
        GpuMesh* dyn_mesh = nullptr;
        std::shared_ptr<std::vector<Vertex>> base_vertices;
        std::vector<Vertex> scratch_vertices;
        std::vector<glm::vec3> prev_positions;
        bool had_prev_anim = false;
        bool had_vertex_motion = false;
        std::shared_ptr<VertexAnimCache> anim_cache;
        std::vector<RigidPartAnim> rigid_parts;
        float anim_frame = 0.0f;
        float anim_fps = 29.97f;
        float anim_start_frame = 0.0f;
        uint32_t anim_frame_count = 0;
        float anim_speed = 1.0f;
        bool anim_playing = false;
        bool anim_loop = true;
        bool anim_dirty = false;
        float last_anim_frame = -1e9f;
        glm::vec3 pos{0.0f};
        glm::vec3 rot_deg{0.0f};
        glm::vec3 scale{1.0f};
        bool use_matrix = false;
        glm::mat4 custom_matrix{1.0f};
        glm::vec4 tint{1.0f};
        bool visible = true;
        bool rt_exclude = false;
        uint64_t source_id = 0;
        std::vector<std::string> sub_mat_names;

        bool IsSwarmCopy() const {
            return dyn_mesh && rt_exclude && name.starts_with("swarm_") &&
                   name.find("_dup") != std::string::npos && !manifest_path.empty();
        }
        std::unordered_map<uint32_t, std::pair<glm::vec4, float>> mat_scale;
    };

    struct LightInstance {
        std::string name;
        LightType type = LightType::Point;
        glm::vec3 pos{0.0f};
        glm::vec3 dir{0.0f, -1.0f, 0.0f};
        glm::vec3 color{1.0f};
        float intensity = 0.0f;
        float outer_range = 8.0f;
        float specular_scale = 1.0f;
        float diffuse_scale = 1.0f;
        float umbra_deg = 40.0f;
        float penumbra_deg = 70.0f;
        bool cast_shadow = false;
        bool enabled = true;
        uint64_t id = 0;
        bool photometric = false;
        float lumen = 0.0f;
        float temperature = 6500.0f;
        float inner_range = 0.2f;
        float exponent = 1.0f;
        float light_size = 0.1f;
    };

    SceneLight PhotometricLight(const LightInstance& l) const;
    std::filesystem::path ResolveAssetPath(const std::string& rel_path) const;
    struct MaterialConfig;
    const GpuMesh* LoadLocalGlb(const std::string& rel_path, const MaterialConfig* materials_cfg = nullptr,
                                const std::string& cache_scope = {}, bool clip_open_set = false,
                                std::vector<std::string>* out_sub_mat_names = nullptr);
    const GpuMesh* LoadVfsFmdl(const std::string& asset_path, const std::string& package_path);
    bool LoadAnimatedProp(const std::string& model_rel_path, const std::string& vac_rel_path, PropInstance& out,
                          const MaterialConfig* materials_cfg = nullptr, const std::string& cache_scope = {},
                          const std::string& native_fmdl = {}, const std::string& native_package = {});
    bool LoadPropManifest(const std::string& manifest_rel_path, PropInstance& out);
    void SyncPropAnimMesh(PropInstance& p);
    void SyncSwarmPoses();
    void DestroyOwnedMeshes(bool defer_gpu = false);
    bool LoadCollisionGlb(const std::string& rel_path, bool clip_open_set = false);
    bool LoadOpenSet(const std::string& glb_rel_path, const std::string& lights_rel_path, uint64_t& next_lid);
    bool LoadSet1E(const std::string& glb_rel_path, uint64_t& next_lid);
    bool LoadSwarmDecals(const std::string& glb_rel_path);
    void LoadSwarm();
    bool LoadToySet(const std::string& glb_rel_path, const std::string& lights_rel_path, uint64_t& next_lid);
    bool LoadSceneJson(bool reuse_open_toy = false);
    bool LoadLuaScript();
    void StopAllAudio();

    Game& game_;
    Vfs& vfs_;
    ModelCache& models_;
    std::filesystem::path content_dir_;

    bool active_ = false;
    bool finished_ = false;
    bool from_ng3_door_ = false;
    float elapsed_ = 0.0f;
    uint64_t next_source_id_ = 0xC0CE0001ull;

    glm::vec3 spawn_pos_{0.0f, 0.0f, 0.85f};
    float spawn_yaw_deg_ = 180.0f;
    float spawn_pitch_deg_ = -2.0f;

    std::vector<PropInstance> statics_;
    std::vector<PropInstance> props_;
    std::unordered_map<std::string, size_t> prop_by_name_;
    std::vector<LightInstance> lights_;
    std::unordered_map<std::string, size_t> light_by_name_;
    std::unordered_map<std::string, glm::vec3> markers_;
    std::unordered_map<std::string, bool> debug_flags_;

    CollisionWorld collision_;
    CollisionWorld end_collision_;
    std::vector<SurfaceTriangle> surfaces_;
    std::unordered_map<std::string, uint32_t> col_owners_;
    std::vector<std::unique_ptr<GpuMesh>> owned_dyn_meshes_;
    ConceptSwarm swarm_;
    std::vector<std::unique_ptr<GpuMesh>> deferred_destroy_meshes_;

    struct CachedSection {
        bool ready = false;
        std::string key;
        std::vector<PropInstance> statics;
        std::vector<PropInstance> props;
        std::unordered_map<std::string, size_t> prop_by_name;
        std::vector<LightInstance> lights;
        std::unordered_map<std::string, size_t> light_by_name;
        std::vector<SurfaceTriangle> surfaces;
        std::unordered_map<std::string, uint32_t> col_owners;
        int lighting_row = -1;
        glm::vec3 ambient_center{-9.5f, 0.5f, 9.0f};
        glm::vec3 ambient_size{32.0f, 12.0f, 24.0f};
    };
    CachedSection main_section_;
    CachedSection end_section_;
    std::unordered_map<std::string, PropInstance> preloaded_props_;

    std::unordered_map<int, std::array<float, 16>> fig1c_head_poses_;
    std::unordered_map<int, glm::vec3> fig1c_ball_poses_;
    std::unordered_map<int, float> fig1c_key_energies_;
    std::unordered_map<int, float> shot1c_door_angles_;
    bool fig1c_tables_loaded_ = false;
    void ParseFig1cTablesFromDisk();

    struct PreloadState;
    std::unique_ptr<PreloadState> preload_;
    struct ParsedSet;
    std::unordered_map<std::string, std::shared_ptr<ParsedSet>> parsed_sets_;
    std::unordered_map<std::string, std::shared_ptr<FmdlModel>> parsed_models_;
    uint32_t texture_limit_ = 0;
    std::shared_ptr<const ParsedSet> OpenSetGlb(const std::string& rel_path, int kind, std::string& converted_key);
    uint32_t TextureLimit() const;
    const ModelEntry* GetSetModel(FmdlModel& model);
    void BeginEndSetAsyncPreload();
    bool IsPreloadWorkerRunning() const;
    bool open_set_loaded_ = false;
    std::string open_set_converted_key_;
    bool set_1e_loaded_ = false;
    std::string set_1e_converted_key_;
    bool swarm_decals_loaded_ = false;
    std::string swarm_decals_converted_key_;
    bool toy_set_loaded_ = false;
    std::unordered_map<uint32_t, float> toy_emitters_;
    float toy_power_ = 1.0f;
    struct ToyEdge {
        float plane_x, min_z, max_z;
    };
    std::optional<ToyEdge> toy_edge_;
    std::optional<uint32_t> school_threshold_;
    std::string toy_set_converted_key_;
    bool end_set_active_ = false;
    std::string end_set_converted_key_;
    bool debug_f8_prev_ = false;
    bool debug_chase_caught_pending_ = false;
    bool lisa_demo_indexed_ = false;
    bool lisa_jumpscare_active_ = false;
    bool big_zoom_ = false;
    float big_zoom_target_ = 2.0f;
    float lean_zoom_ = 0.0f;

    std::string look_preset_ = "concept";
    float look_blend_ = 1.0f;
    float fog_density_ = 0.018f;
    glm::vec3 fog_color_{0.04f, 0.06f, 0.09f};
    float fog_near_ = 1.5f;
    float fog_far_ = 26.0f;
    float fog_falloff_ = 0.03f;
    bool bloom_override_ = false;
    float bloom_weight_ = 0.25f;
    float bloom_extraction_ = 2.6f;
    float bloom_size_ = 1.5f;
    bool video_softness_ = false;
    float blur_fetch_band_ = 0.90f;
    float blur_blend_rate_ = 0.45f;
    bool screen_distortion_ = false;
    glm::vec3 black_lift_{0.012f, 0.018f, 0.026f};
    glm::vec3 color_scale_{0.94f, 1.01f, 1.09f};
    float exposure_ev_ = -0.35f;
    bool pinned_exposure_ = false;
    float start_slope_ = 0.36f;
    float end_slope_ = 0.58f;
    glm::vec3 ambient_sh_{0.018f, 0.022f, 0.028f};
    float grain_strength_ = 0.70f;
    bool dof_enabled_ = true;
    float dof_focus_dist_ = 0.0f;
    float dof_aperture_ = 3.4f;
    float dof_focal_length_ = 34.0f;
    uint32_t dof_flags_ = 0;
    float dof_near_limit_ = 0.0f;
    bool dof_focus_target_enabled_ = false;
    bool air_dust_ = false;
    glm::vec3 dof_focus_target_{0.0f};
    float shutter_speed_ = 1.0f / 42.0f;
    float gi_boost_ = 1.65f;
    float lens_ca_px_ = 0.85f;
    float lens_vignette_ = 0.24f;
    float lens_softness_ = 0.22f;
    float lens_smear_px_ = 0.0f;
    float lens_smear_angle_deg_ = 0.0f;
    bool filmic_grade_active_ = true;
    float filmic_saturation_ = 0.86f;
    float filmic_contrast_ = 0.90f;
    float filmic_highlight_roll_ = 0.45f;
    float filmic_mid_gamma_ = 1.00f;
    glm::vec3 filmic_shadow_tint_{0.90f, 0.98f, 1.05f};
    glm::vec3 filmic_highlight_tint_{0.98f, 1.00f, 1.02f};
    float filmic_burnt_ = 0.0f;
    glm::vec3 filmic_lift_{-1.0f, -1.0f, -1.0f};
    float haze_scatter_ = 0.045f;
    float haze_anisotropy_ = 0.50f;
    float haze_height_falloff_ = 0.40f;
    float haze_max_dist_ = 14.0f;
    float haze_base_y_ = 0.0f;
    glm::vec3 haze_tint_{0.86f, 0.95f, 1.04f};
    float vol_smoke_density_ = 0.0f;
    glm::vec3 vol_smoke_center_{0.0f};
    glm::vec3 vol_smoke_extents_{1.0f};
    float vol_smoke_height_falloff_ = 1.0f;
    float vol_smoke_floor_y_ = 0.0f;
    glm::vec3 vol_smoke_albedo_{0.75f, 0.78f, 0.82f};
    float vol_smoke_ambient_ = 0.15f;
    float vol_smoke_light_gain_ = 1.2f;
    float vol_smoke_noise_scale_ = 0.9f;
    float vol_smoke_phase_ = 0.0f;
    std::vector<std::array<glm::vec4, 2>> puffs_;
    int lighting_row_ = -1;
    glm::vec3 ambient_center_{-9.5f, 0.5f, 9.0f};
    glm::vec3 ambient_size_{32.0f, 12.0f, 24.0f};

    bool chase_running_ = false;

    float shake_intensity_ = 0.0f;
    float shake_remaining_ = 0.0f;
    float shake_phase_ = 0.0f;
    glm::vec3 shake_offset_{0.0f};
    float shake_roll_ = 0.0f;
    float tremble_target_ = 0.0f;
    float tremble_ = 0.0f;
    float tremble_phase_ = 0.0f;
    float tremble_yaw_ = 0.0f;
    float tremble_pitch_ = 0.0f;

    struct CachedPcm {
        uint32_t rate = 48000;
        uint32_t channels = 1;
        std::vector<int16_t> samples;
    };

    TitleOverlay overlay_;
    uint32_t title_atlas_tex_ = 0;
    std::unordered_map<std::string, CachedPcm> pcm_cache_;
    std::vector<uint32_t> active_playing_ids_;
    std::unordered_map<uint32_t, std::shared_ptr<std::atomic<float>>> ambience_gain_;
    std::optional<Camera> camera_override_;
};

}
