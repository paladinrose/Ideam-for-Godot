#pragma once

/**
 * @file material_fx.h
 * @brief Dynamic layered material property tweening and conflict-resolution controller (`MaterialFX`).
 *
 * Replaces legacy `Material_FX`, `Mesh_Material_FX`, and `Recolor_On_Gradient` with a single
 * DOD-backed `godot::Node` driving `ShaderMaterial`, `StandardMaterial3D` / `ORMMaterial3D`,
 * or `GeometryInstance3D` per-instance shader uniforms (`instance_shader_parameters`).
 *
 * @note Thread-safety: Scene-tree node interacting with `Material` properties and
 *       `MeshInstance3D` / `GeometryInstance3D`; all calls must run on the Godot main thread.
 */

#include "export.h"
#include "core/materials/materials_common.h"
#include "godot/materials/material_effect_resource.h"
#include "godot/materials/materials_dod.h"

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Node orchestrating priority/additive/averaged `MaterialEffectResource` tracks onto a material or mesh.
 */
class IDEAM_PRESENTATION_API MaterialFX : public godot::Node {
    GDCLASS(MaterialFX, godot::Node)

private:
    struct ChannelSlotMeta {
        uint64_t hash = 0ULL;
        godot::StringName property_name;
        core::MaterialChannelValueKind kind = core::MaterialChannelValueKind::FLOAT;
        core::MaterialBlendMode blend_mode  = core::MaterialBlendMode::PRIORITY;
        bool base_captured                  = false;
        godot::Ref<godot::Texture2D> base_texture;
    };

    godot::Ref<godot::Material> target_material_;
    godot::NodePath mesh_source_;
    int32_t surface_channel_          = 0;
    bool use_instance_shader_params_  = false;
    bool auto_process_                = true;
    float epsilon_                    = 1e-4f;
    godot::TypedArray<MaterialEffectResource> effects_;

    MaterialsDOD dod_;
    std::vector<ChannelSlotMeta> channel_metas_;
    std::vector<godot::Ref<godot::Texture2D>> sample_textures_;
    std::vector<uint32_t> track_ids_;
    bool is_ready_                    = false;
    bool tracks_dirty_                = true;

    void _sync_target_from_mesh();
    void _rebuild_tracks_and_channels();
    void _ensure_channel_slot(
        const godot::String &p_name,
        core::MaterialChannelValueKind p_kind,
        core::MaterialBlendMode p_blend_mode
    );
    [[nodiscard]] godot::Variant _read_target_property(const godot::StringName &p_name) const;
    void _write_target_property(const godot::StringName &p_name, const godot::Variant &p_val) const;
    uint32_t _apply_resolved_channels(bool p_force_all);

protected:
    static void _bind_methods();

public:
    MaterialFX() = default;
    ~MaterialFX() override = default;

    void _ready() override;
    void _process(double p_delta) override;

    void set_target_material(const godot::Ref<godot::Material> &p_material);
    [[nodiscard]] godot::Ref<godot::Material> get_target_material() const { return target_material_; }

    void set_mesh_source(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_mesh_source() const { return mesh_source_; }

    void set_surface_channel(int32_t p_channel);
    [[nodiscard]] int32_t get_surface_channel() const noexcept { return surface_channel_; }

    void set_use_instance_shader_parameters(bool p_enabled);
    [[nodiscard]] bool get_use_instance_shader_parameters() const noexcept { return use_instance_shader_params_; }

    void set_auto_process(bool p_enabled);
    [[nodiscard]] bool get_auto_process() const noexcept { return auto_process_; }

    void set_epsilon(float p_epsilon);
    [[nodiscard]] float get_epsilon() const noexcept { return epsilon_; }

    void set_effects(const godot::TypedArray<MaterialEffectResource> &p_effects);
    [[nodiscard]] godot::TypedArray<MaterialEffectResource> get_effects() const { return effects_; }

    /** @brief Binds `p_mesh` (resolving its surface override or active material when not using instance uniforms). */
    void bind_mesh_instance(godot::MeshInstance3D *p_mesh, int32_t p_surface_channel = 0);

    /** @brief Appends `p_effect` if not already attached and returns its slot index. */
    int32_t add_effect(const godot::Ref<MaterialEffectResource> &p_effect);

    /** @brief Removes `p_effect` if attached. */
    void remove_effect(const godot::Ref<MaterialEffectResource> &p_effect);

    /** @brief Removes the effect at `p_index`. */
    void remove_effect_at(int32_t p_index);

    /** @brief Finds the index of the first effect whose `effect_name` matches `p_name`, or `-1`. */
    [[nodiscard]] int32_t find_effect_index(const godot::StringName &p_name) const;

    /** @brief Immediately sets normalized progress `[0, 1]` on effect `p_index` and resolves channels. */
    void set_effect_value(int32_t p_index, float p_value);

    /** @brief Returns current normalized progress `[0, 1]` on effect `p_index`. */
    [[nodiscard]] float get_effect_value(int32_t p_index) const;

    /** @brief Starts a DOD tween on effect `p_index` toward `p_target_value`. */
    void tween_effect(
        int32_t p_index,
        float p_target_value,
        float p_duration = -1.0f,
        int32_t p_override_priority = -1
    );

    /** @brief Finds effect by `effect_name` and starts `tween_effect()`. */
    bool tween_effect_by_name(
        const godot::StringName &p_name,
        float p_target_value,
        float p_duration = -1.0f,
        int32_t p_override_priority = -1
    );

    /** @brief Tweens effect `p_index` back to its `MaterialEffectResource::default_value`. */
    void tween_effect_to_default(int32_t p_index, float p_duration = -1.0f);

    /** @brief Cancels any active tween on effect `p_index` and restores its base priority. */
    void stop_effect_tween(int32_t p_index);

    /** @brief Resets all attached effects to their default values and resolves channels. */
    void reset_all_to_default();

    /** @brief Advances all DOD effect tracks by `p_delta` seconds and applies dirty channel updates. */
    int32_t step_effects(float p_delta);

    /** @brief Samples all tracks at their current progress, blends channels, and writes updates. */
    int32_t evaluate_and_apply();

    /** @brief Restores all tracked material/instance properties to their captured baseline values. */
    void restore_base_values();

    /** @brief Returns a telemetry dictionary snapshot from the underlying `MaterialsDOD` instance. */
    [[nodiscard]] godot::Dictionary get_telemetry() const;
};

} // namespace ideam::godot_ext
