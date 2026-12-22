#pragma once

/**
 * @file data_oriented_lighting.h
 * @brief SceneTree coordinator (`DataOrientedLighting`) batch-stepping registered
 *        `LightSource3D` fixtures, `Light3D` emitters, `LightmapSwapper` transitions,
 *        `LightProbeGrid3D` SH GI volumes, and optional `RenderingDevice` `std430` SSBO sync.
 *
 * @note Thread-safety: Scene-tree node tracking objects via `godot::ObjectID`; all calls
 *       must run on the Godot main thread.
 */

#include "export.h"
#include "core/lighting/lighting_common.h"
#include "godot/lighting/light_probe_grid_3d.h"
#include "godot/lighting/light_source_3d.h"
#include "godot/lighting/lighting_dod.h"
#include "godot/lighting/lightmap_swapper.h"

#include <godot_cpp/classes/light3d.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief SceneTree coordinator enforcing perceptual active-light and shadow budgets via `LightingDOD`.
 */
class IDEAM_PRESENTATION_API DataOrientedLighting : public godot::Node {
    GDCLASS(DataOrientedLighting, godot::Node)

private:
    struct StandaloneLightEntry {
        godot::ObjectID light_id;
        float base_energy     = 1.0f;
        float priority        = 1.0f;
        int32_t shadow_policy = 0;
        bool base_cast_shadow = false;
        bool has_captured     = false;
    };

    static godot::ObjectID active_singleton_id_;

    bool auto_process_              = true;
    godot::NodePath viewer_camera_path_;
    int32_t max_active_lights_      = 64;
    int32_t max_shadow_casters_     = 8;
    float shadow_hysteresis_margin_ = 0.15f;
    float fade_begin_distance_      = 40.0f;
    float fade_end_distance_        = 100.0f;
    float min_importance_threshold_ = 0.005f;
    float view_cone_weight_         = 0.35f;
    float cluster_cell_size_        = 8.0f;
    bool enable_gpu_ssbo_sync_      = false;
    bool auto_rebake_probe_grids_   = false;

    LightingDOD dod_;
    std::vector<godot::ObjectID> registered_source_ids_;
    std::vector<StandaloneLightEntry> registered_lights_;
    std::vector<godot::ObjectID> registered_swapper_ids_;
    std::vector<godot::ObjectID> registered_probe_grid_ids_;
    bool is_ready_                  = false;

    void _prune_stale_ids();
    [[nodiscard]] core::LightBudgetConfigPOD _build_budget_config() const;

protected:
    static void _bind_methods();

public:
    DataOrientedLighting() = default;
    ~DataOrientedLighting() override;

    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;
    void _process(double p_delta) override;

    /** @brief Returns the currently active SceneTree `DataOrientedLighting` coordinator, or `nullptr`. */
    [[nodiscard]] static DataOrientedLighting *get_active_coordinator() noexcept;

    void set_auto_process(bool p_enabled);
    [[nodiscard]] bool get_auto_process() const noexcept { return auto_process_; }

    void set_viewer_camera_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_viewer_camera_path() const { return viewer_camera_path_; }

    void set_max_active_lights(int32_t p_max);
    [[nodiscard]] int32_t get_max_active_lights() const noexcept { return max_active_lights_; }

    void set_max_shadow_casters(int32_t p_max);
    [[nodiscard]] int32_t get_max_shadow_casters() const noexcept { return max_shadow_casters_; }

    void set_shadow_hysteresis_margin(float p_margin);
    [[nodiscard]] float get_shadow_hysteresis_margin() const noexcept { return shadow_hysteresis_margin_; }

    void set_fade_begin_distance(float p_dist);
    [[nodiscard]] float get_fade_begin_distance() const noexcept { return fade_begin_distance_; }

    void set_fade_end_distance(float p_dist);
    [[nodiscard]] float get_fade_end_distance() const noexcept { return fade_end_distance_; }

    void set_min_importance_threshold(float p_threshold);
    [[nodiscard]] float get_min_importance_threshold() const noexcept { return min_importance_threshold_; }

    void set_view_cone_weight(float p_weight);
    [[nodiscard]] float get_view_cone_weight() const noexcept { return view_cone_weight_; }

    void set_cluster_cell_size(float p_size);
    [[nodiscard]] float get_cluster_cell_size() const noexcept { return cluster_cell_size_; }

    void set_enable_gpu_ssbo_sync(bool p_enabled);
    [[nodiscard]] bool get_enable_gpu_ssbo_sync() const noexcept { return enable_gpu_ssbo_sync_; }

    void set_auto_rebake_probe_grids(bool p_enabled);
    [[nodiscard]] bool get_auto_rebake_probe_grids() const noexcept { return auto_rebake_probe_grids_; }

    bool register_light_source(LightSource3D *p_source);
    void unregister_light_source(LightSource3D *p_source);

    bool register_light(godot::Light3D *p_light, float p_priority = 1.0f, int32_t p_shadow_policy = 0);
    void unregister_light(godot::Light3D *p_light);

    bool register_lightmap_swapper(LightmapSwapper *p_swapper);
    void unregister_lightmap_swapper(LightmapSwapper *p_swapper);

    bool register_probe_grid(LightProbeGrid3D *p_grid);
    void unregister_probe_grid(LightProbeGrid3D *p_grid);

    [[nodiscard]] int32_t get_registered_light_count();

    /** @brief Advances registered swappers, modulators, importance budgets, and GPU/GI sync. */
    int32_t step_batch(float p_delta);

    /** @brief Packs visible lights and uploads them to the owned `RenderingDevice` SSBO. */
    bool sync_gpu_ssbo();

    [[nodiscard]] godot::RID get_gpu_light_ssbo_rid() const noexcept { return dod_.get_gpu_light_ssbo_rid(); }
    [[nodiscard]] int32_t get_packed_gpu_light_count() const noexcept { return static_cast<int32_t>(dod_.get_packed_gpu_light_count()); }

    /** @brief Queries blended SH irradiance across registered `LightProbeGrid3D` volumes. */
    [[nodiscard]] godot::Color sample_sh_irradiance(const godot::Vector3 &p_world_pos, const godot::Vector3 &p_normal);

    /** @brief Returns aggregated DOD counters and budget stats. */
    [[nodiscard]] godot::Dictionary get_telemetry();

    /** @brief Direct read access to the underlying `LightingDOD` instance. */
    [[nodiscard]] const LightingDOD &get_dod() const noexcept { return dod_; }

    /**
     * @brief Runs `LightImportanceCullQueryLogic` + `LightStd430PackTransformLogic` honoring
     *        Tier 0 `HERO_LIGHT_PRIORITY` in `p_group_masks`.
     */
    [[nodiscard]] static godot::Dictionary evaluate_hero_light_wave(
        const godot::PackedVector3Array &p_positions,
        const godot::PackedFloat32Array &p_energies,
        const godot::PackedFloat32Array &p_ranges,
        const godot::PackedInt32Array &p_group_masks,
        const godot::Vector3 &p_viewer_pos,
        float p_max_distance = 100.0f,
        float p_min_importance = 0.05f
    );
};

} // namespace ideam::godot_ext
