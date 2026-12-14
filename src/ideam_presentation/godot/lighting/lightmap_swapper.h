#pragma once

/**
 * @file lightmap_swapper.h
 * @brief Modernized C++26 DOD lightmap & lighting-state switcher (`LightmapSwapper`)
 *        upgraded from legacy `lightmap_swapper.gd`.
 *
 * Manages named/indexed `LightmapGIData` + optional `Environment` presets, per-state
 * bitmask gating over `Light3D` and `LightSource3D` nodes, smooth eased transitions,
 * and optional `RenderingDevice` compute lightmap texture blending (`lightmap_blend.glsl`).
 *
 * @note Thread-safety: Scene-tree node modifying `LightmapGI`, `WorldEnvironment`, `Light3D`,
 *       and `RenderingDevice` compute pipelines; all calls must occur on the Godot main thread.
 */

#include "export.h"
#include "core/lighting/lighting_common.h"

#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/lightmap_gi_data.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Switches and transitions baked `LightmapGI` datasets, environments, and linked lights.
 */
class IDEAM_PRESENTATION_API LightmapSwapper : public godot::Node {
    GDCLASS(LightmapSwapper, godot::Node)

public:
    enum EaseMode : int32_t {
        EASE_LINEAR      = static_cast<int32_t>(core::LightmapTransitionEase::LINEAR),
        EASE_SMOOTHSTEP  = static_cast<int32_t>(core::LightmapTransitionEase::SMOOTHSTEP),
        EASE_IN          = static_cast<int32_t>(core::LightmapTransitionEase::EASE_IN),
        EASE_OUT         = static_cast<int32_t>(core::LightmapTransitionEase::EASE_OUT),
        EASE_IN_OUT      = static_cast<int32_t>(core::LightmapTransitionEase::EASE_IN_OUT)
    };

private:
    static constexpr const char *BLEND_SHADER_PATH =
        "res://addons/ideam_presentation/shaders/lighting/lightmap_blend.glsl";

    godot::NodePath lightmap_gi_path_;
    godot::NodePath world_environment_path_;
    godot::TypedArray<godot::LightmapGIData> lightmap_states_;
    godot::PackedStringArray state_names_;
    godot::TypedArray<godot::Environment> state_environments_;
    godot::PackedInt64Array state_light_masks_;
    godot::TypedArray<godot::NodePath> linked_light_paths_;
    godot::TypedArray<godot::NodePath> linked_light_source_paths_;

    int32_t active_state_index_   = 0;
    float swap_threshold_         = 0.5f;
    float transition_energy_dip_  = 0.15f;
    bool auto_process_            = true;

    bool transitioning_           = false;
    bool swapped_mid_transition_  = false;
    int32_t from_state_index_     = 0;
    int32_t target_state_index_   = 0;
    float transition_elapsed_     = 0.0f;
    float transition_duration_    = 1.0f;
    int32_t transition_ease_      = EASE_SMOOTHSTEP;
    bool is_ready_                = false;

    godot::RID rd_blend_shader_;
    godot::RID rd_blend_pipeline_;

    void _apply_state_immediate(int32_t p_index, bool p_emit_signal);
    void _apply_transition_dip(float p_dip_factor);
    void _release_rd_pipeline() noexcept;
    [[nodiscard]] bool _ensure_rd_pipeline();

protected:
    static void _bind_methods();

public:
    LightmapSwapper() = default;
    ~LightmapSwapper() override;

    void _ready() override;
    void _exit_tree() override;
    void _process(double p_delta) override;

    void set_lightmap_gi_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_lightmap_gi_path() const { return lightmap_gi_path_; }

    void set_world_environment_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_world_environment_path() const { return world_environment_path_; }

    void set_lightmap_states(const godot::TypedArray<godot::LightmapGIData> &p_states);
    [[nodiscard]] godot::TypedArray<godot::LightmapGIData> get_lightmap_states() const { return lightmap_states_; }

    void set_state_names(const godot::PackedStringArray &p_names);
    [[nodiscard]] godot::PackedStringArray get_state_names() const { return state_names_; }

    void set_state_environments(const godot::TypedArray<godot::Environment> &p_envs);
    [[nodiscard]] godot::TypedArray<godot::Environment> get_state_environments() const { return state_environments_; }

    void set_state_light_masks(const godot::PackedInt64Array &p_masks);
    [[nodiscard]] godot::PackedInt64Array get_state_light_masks() const { return state_light_masks_; }

    void set_linked_light_paths(const godot::TypedArray<godot::NodePath> &p_paths);
    [[nodiscard]] godot::TypedArray<godot::NodePath> get_linked_light_paths() const { return linked_light_paths_; }

    void set_linked_light_source_paths(const godot::TypedArray<godot::NodePath> &p_paths);
    [[nodiscard]] godot::TypedArray<godot::NodePath> get_linked_light_source_paths() const { return linked_light_source_paths_; }

    void set_active_state_index(int32_t p_index);
    [[nodiscard]] int32_t get_active_state_index() const noexcept { return active_state_index_; }

    void set_swap_threshold(float p_threshold);
    [[nodiscard]] float get_swap_threshold() const noexcept { return swap_threshold_; }

    void set_transition_energy_dip(float p_dip);
    [[nodiscard]] float get_transition_energy_dip() const noexcept { return transition_energy_dip_; }

    void set_auto_process(bool p_enabled);
    [[nodiscard]] bool get_auto_process() const noexcept { return auto_process_; }

    /** @brief Immediately switches to state `p_index`. */
    bool set_active_state(int32_t p_index);

    /** @brief Immediately switches to the state whose `state_names` entry matches `p_name`. */
    bool set_active_state_by_name(const godot::StringName &p_name);

    /** @brief Smoothly transitions from the current state to `p_target_index` over `p_duration` seconds. */
    bool transition_to_state(int32_t p_target_index, float p_duration = 1.0f, int32_t p_ease_mode = EASE_SMOOTHSTEP);

    /** @brief Smoothly transitions to the named state over `p_duration` seconds. */
    bool transition_to_state_by_name(const godot::StringName &p_name, float p_duration = 1.0f, int32_t p_ease_mode = EASE_SMOOTHSTEP);

    /** @brief Cancels any active transition and snaps to the current `active_state_index`. */
    void cancel_transition();

    /** @brief Advances any active state transition by `p_delta` seconds. */
    void step_transition(float p_delta);

    [[nodiscard]] int32_t get_state_count() const;
    [[nodiscard]] godot::String get_state_name(int32_t p_index) const;
    [[nodiscard]] bool is_transitioning() const noexcept { return transitioning_; }
    [[nodiscard]] float get_transition_progress() const noexcept;

    /**
     * @brief Dispatches `lightmap_blend.glsl` on `RenderingDevice` to blend two storage textures into `p_tex_out`.
     * @return `true` when dispatched cleanly; `false` on invalid RIDs or headless/Compatibility renderers.
     */
    bool blend_lightmap_textures_rd(
        const godot::RID &p_tex_a,
        const godot::RID &p_tex_b,
        const godot::RID &p_tex_out,
        float p_weight,
        const godot::Vector2i &p_texture_size
    );
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::LightmapSwapper::EaseMode);
