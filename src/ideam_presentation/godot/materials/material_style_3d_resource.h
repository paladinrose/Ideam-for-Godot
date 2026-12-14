#pragma once

/**
 * @file material_style_3d_resource.h
 * @brief `IdeamMaterials` extension of Tier 0 `Style3DResource` adding typed PBR and
 *        shader parameter overrides plus optional `MaterialEffectResource` attachment.
 *
 * Mirrors `DesignStyle3DResource` in `ideam_spatial` by inheriting `Style3DResource`
 * from `ideam_foundation` (`B1.2`) with zero circular pack dependencies.
 *
 * @note Thread-safety: Resource mutations and `Material` applications must occur on the
 *       Godot main thread.
 */

#include "export.h"
#include "godot/controls/style_3d_resource.h"
#include "godot/materials/material_effect_resource.h"

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Material-domain `Style3DResource` carrying PBR scalar/color/texture/shader overrides.
 */
class IDEAM_PRESENTATION_API MaterialStyle3DResource : public Style3DResource {
    GDCLASS(MaterialStyle3DResource, Style3DResource)

private:
    bool has_albedo_override_     = false;
    godot::Color albedo_override_ = godot::Color(1.0f, 1.0f, 1.0f, 1.0f);

    bool has_emission_override_     = false;
    godot::Color emission_override_ = godot::Color(0.0f, 0.0f, 0.0f, 1.0f);

    float roughness_override_ = -1.0f; ///< `< 0.0f` leaves target roughness untouched.
    float metallic_override_  = -1.0f; ///< `< 0.0f` leaves target metallic untouched.

    godot::Dictionary color_parameters_;   ///< `StringName -> Color`
    godot::Dictionary scalar_parameters_;  ///< `StringName -> float`
    godot::Dictionary texture_parameters_; ///< `StringName -> Texture2D`
    godot::Ref<MaterialEffectResource> default_effect_;

protected:
    static void _bind_methods();

public:
    MaterialStyle3DResource() = default;
    ~MaterialStyle3DResource() override = default;

    void set_has_albedo_override(bool p_enabled);
    [[nodiscard]] bool get_has_albedo_override() const noexcept { return has_albedo_override_; }

    void set_albedo_color_override(const godot::Color &p_color);
    [[nodiscard]] godot::Color get_albedo_color_override() const noexcept { return albedo_override_; }

    void set_has_emission_override(bool p_enabled);
    [[nodiscard]] bool get_has_emission_override() const noexcept { return has_emission_override_; }

    void set_emission_color_override(const godot::Color &p_color);
    [[nodiscard]] godot::Color get_emission_color_override() const noexcept { return emission_override_; }

    void set_roughness_override(float p_roughness);
    [[nodiscard]] float get_roughness_override() const noexcept { return roughness_override_; }

    void set_metallic_override(float p_metallic);
    [[nodiscard]] float get_metallic_override() const noexcept { return metallic_override_; }

    void set_color_parameters(const godot::Dictionary &p_params);
    [[nodiscard]] godot::Dictionary get_color_parameters() const { return color_parameters_; }

    void set_scalar_parameters(const godot::Dictionary &p_params);
    [[nodiscard]] godot::Dictionary get_scalar_parameters() const { return scalar_parameters_; }

    void set_texture_parameters(const godot::Dictionary &p_params);
    [[nodiscard]] godot::Dictionary get_texture_parameters() const { return texture_parameters_; }

    void set_default_effect(const godot::Ref<MaterialEffectResource> &p_effect);
    [[nodiscard]] godot::Ref<MaterialEffectResource> get_default_effect() const { return default_effect_; }

    void set_color_parameter(const godot::StringName &p_name, const godot::Color &p_color);
    [[nodiscard]] godot::Color get_color_parameter(
        const godot::StringName &p_name,
        const godot::Color &p_fallback = godot::Color(1.0f, 1.0f, 1.0f, 1.0f)
    ) const;

    void set_scalar_parameter(const godot::StringName &p_name, float p_value);
    [[nodiscard]] float get_scalar_parameter(const godot::StringName &p_name, float p_fallback = 0.0f) const;

    void set_texture_parameter(const godot::StringName &p_name, const godot::Ref<godot::Texture2D> &p_texture);
    [[nodiscard]] godot::Ref<godot::Texture2D> get_texture_parameter(const godot::StringName &p_name) const;

    /**
     * @brief Applies this rule's PBR and shader parameter overrides to `p_material`.
     * @return `true` if `p_material` was valid and updated.
     */
    bool apply_to_material(const godot::Ref<godot::Material> &p_material) const;

    /**
     * @brief Applies `material_override` (if set) or styles existing surface materials on `p_mesh`.
     * @param p_surface_index Target surface index, or `-1` to apply across all surfaces.
     * @return Number of surfaces modified.
     */
    int32_t apply_to_mesh_instance(godot::MeshInstance3D *p_mesh, int32_t p_surface_index = -1) const;
};

} // namespace ideam::godot_ext
