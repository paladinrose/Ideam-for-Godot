#pragma once

/**
 * @file light_source_3d.h
 * @brief Modernized C++26 DOD lighting fixture node (`LightSource3D`) unifying legacy
 *        `LightSource3D` and `Flicker_Effect` with synchronized emissive materials,
 *        shadow-toggle optimization, Kelvin temperature support, and importance budgeting.
 *
 * @note Thread-safety: Scene-tree node modifying `Light3D` and `Material` properties;
 *       all calls must run on the Godot main thread.
 */

#include "export.h"
#include "core/lighting/lighting_common.h"
#include "godot/lighting/light_flicker_profile_resource.h"

#include <godot_cpp/classes/light3d.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Synchronized light + emissive fixture controller with DOD flicker modulation and budget overrides.
 */
class IDEAM_PRESENTATION_API LightSource3D : public godot::Node3D {
    GDCLASS(LightSource3D, godot::Node3D)

public:
    enum ShadowPolicy : int32_t {
        SHADOW_AUTO_BUDGET = static_cast<int32_t>(core::LightShadowPolicy::AUTO_BUDGET),
        SHADOW_ALWAYS_ON   = static_cast<int32_t>(core::LightShadowPolicy::ALWAYS_ON),
        SHADOW_ALWAYS_OFF  = static_cast<int32_t>(core::LightShadowPolicy::ALWAYS_OFF)
    };

private:
    struct ManagedLightEntry {
        godot::ObjectID light_id;
        godot::Vector3 base_local_position;
        bool base_cast_shadow = false;
        bool has_base_pos     = false;
    };

    struct ManagedMeshEntry {
        godot::ObjectID mesh_id;
        int32_t surface_index = 0;
        bool toggle_shadow    = true;
        bool make_unique      = true;
        godot::Ref<godot::Material> active_material;
    };

    godot::TypedArray<godot::NodePath> light_paths_;
    bool auto_collect_child_lights_ = true;

    bool is_lit_                   = true;
    float energy_                  = 1.0f;
    float energy_to_emission_      = 1.0f;
    godot::Color color_            = godot::Color(1.0f, 1.0f, 1.0f, 1.0f);
    bool use_color_temperature_    = false;
    float color_temperature_k_     = 6500.0f;

    godot::Ref<LightFlickerProfileResource> flicker_profile_;
    bool flicker_enabled_          = false;
    bool auto_process_             = true;

    float importance_priority_     = 1.0f;
    int32_t shadow_policy_         = SHADOW_AUTO_BUDGET;

    godot::TypedArray<godot::NodePath> source_mesh_paths_;
    godot::PackedInt32Array source_surface_indices_;
    godot::Array toggle_mesh_shadows_;
    godot::Array make_material_unique_;
    godot::StringName emission_shader_param_        = godot::StringName("emission_color");
    godot::StringName emission_energy_shader_param_ = godot::StringName("emission_energy");

    std::vector<ManagedLightEntry> bound_lights_;
    std::vector<ManagedMeshEntry> bound_meshes_;
    core::LightModulatorPOD modulator_{};
    bool modulator_initialized_ = false;

    float budget_energy_mult_     = 1.0f;
    bool budget_visible_allowed_  = true;
    bool budget_shadow_allowed_   = true;
    bool budget_override_active_  = false;

    godot::Color effective_color_ = godot::Color(1.0f, 1.0f, 1.0f, 1.0f);
    float effective_energy_       = 1.0f;
    godot::Vector3 current_pos_offset_;
    bool is_ready_                = false;

    void _sync_modulator_from_profile();
    void _resolve_lights();
    [[nodiscard]] godot::Color _compute_base_color() const noexcept;
    void _apply_to_targets();

protected:
    static void _bind_methods();

public:
    LightSource3D() = default;
    ~LightSource3D() override = default;

    void _ready() override;
    void _process(double p_delta) override;

    void set_light_paths(const godot::TypedArray<godot::NodePath> &p_paths);
    [[nodiscard]] godot::TypedArray<godot::NodePath> get_light_paths() const { return light_paths_; }

    void set_auto_collect_child_lights(bool p_enabled);
    [[nodiscard]] bool get_auto_collect_child_lights() const noexcept { return auto_collect_child_lights_; }

    void set_is_lit(bool p_lit);
    [[nodiscard]] bool get_is_lit() const noexcept { return is_lit_; }

    void set_energy(float p_energy);
    [[nodiscard]] float get_energy() const noexcept { return energy_; }

    void set_energy_to_emission(float p_ratio);
    [[nodiscard]] float get_energy_to_emission() const noexcept { return energy_to_emission_; }

    void set_color(const godot::Color &p_color);
    [[nodiscard]] godot::Color get_color() const noexcept { return color_; }

    void set_use_color_temperature(bool p_enabled);
    [[nodiscard]] bool get_use_color_temperature() const noexcept { return use_color_temperature_; }

    void set_color_temperature_kelvin(float p_kelvin);
    [[nodiscard]] float get_color_temperature_kelvin() const noexcept { return color_temperature_k_; }

    void set_flicker_profile(const godot::Ref<LightFlickerProfileResource> &p_profile);
    [[nodiscard]] godot::Ref<LightFlickerProfileResource> get_flicker_profile() const { return flicker_profile_; }

    void set_flicker_enabled(bool p_enabled);
    [[nodiscard]] bool get_flicker_enabled() const noexcept { return flicker_enabled_; }

    void set_auto_process(bool p_enabled);
    [[nodiscard]] bool get_auto_process() const noexcept { return auto_process_; }

    void set_importance_priority(float p_priority);
    [[nodiscard]] float get_importance_priority() const noexcept { return importance_priority_; }

    void set_shadow_policy(int32_t p_policy);
    [[nodiscard]] int32_t get_shadow_policy() const noexcept { return shadow_policy_; }

    void set_source_mesh_paths(const godot::TypedArray<godot::NodePath> &p_paths);
    [[nodiscard]] godot::TypedArray<godot::NodePath> get_source_mesh_paths() const { return source_mesh_paths_; }

    void set_source_surface_indices(const godot::PackedInt32Array &p_indices);
    [[nodiscard]] godot::PackedInt32Array get_source_surface_indices() const { return source_surface_indices_; }

    void set_toggle_mesh_shadows(const godot::Array &p_flags);
    [[nodiscard]] godot::Array get_toggle_mesh_shadows() const { return toggle_mesh_shadows_; }

    void set_make_material_unique(const godot::Array &p_flags);
    [[nodiscard]] godot::Array get_make_material_unique() const { return make_material_unique_; }

    void set_emission_shader_param(const godot::StringName &p_param);
    [[nodiscard]] godot::StringName get_emission_shader_param() const { return emission_shader_param_; }

    void set_emission_energy_shader_param(const godot::StringName &p_param);
    [[nodiscard]] godot::StringName get_emission_energy_shader_param() const { return emission_energy_shader_param_; }

    /** @brief Resolves `source_mesh_paths` and deduplicates unique emissive materials. */
    void gather_source_materials();

    /** @brief Collects direct child `Light3D` nodes when `auto_collect_child_lights` is enabled. */
    void collect_child_lights();

    /** @brief Binds a `Light3D` instance directly at runtime. */
    void add_light_node(godot::Light3D *p_light);

    /** @brief Binds a `MeshInstance3D` surface as a synchronized emissive fixture. */
    void add_source_mesh_node(
        godot::MeshInstance3D *p_mesh,
        int32_t p_surface_index = 0,
        bool p_toggle_shadow = true,
        bool p_unique_material = true
    );

    /** @brief Re-applies current lit/color/energy/shadow state to all bound lights and materials. */
    void apply_state();

    /** @brief Advances the local DOD modulator by `p_delta` seconds and applies outputs. */
    void step_modulation(float p_delta);

    /** @brief Applies coordinator budget constraints without mutating authored base properties. */
    void apply_budget_override(float p_energy_mult, bool p_shadow_allowed, bool p_visible_allowed);

    /** @brief Clears any coordinator budget override and restores authored state. */
    void reset_budget_override();

    [[nodiscard]] godot::Color get_effective_color() const noexcept { return effective_color_; }
    [[nodiscard]] float get_effective_energy() const noexcept { return effective_energy_; }
    [[nodiscard]] int32_t get_bound_light_count() const noexcept { return static_cast<int32_t>(bound_lights_.size()); }
    [[nodiscard]] int32_t get_bound_material_count() const noexcept { return static_cast<int32_t>(bound_meshes_.size()); }

    /** @brief Populates a `LightInstancePOD` representing this fixture's primary emitter for coordinator budgeting. */
    [[nodiscard]] core::LightInstancePOD build_primary_light_pod(uint16_t p_owner_slot) const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::LightSource3D::ShadowPolicy);
