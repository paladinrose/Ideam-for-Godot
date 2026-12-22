#pragma once

/**
 * @file surface_accumulation_profile.h
 * @brief Tier 0 Godot `Resource` describing directional, contact-height, crevice, and
 *        edge-wear surface accumulation layers (rain streaks, grime, soot, snow, wear).
 *
 * @note Layer: `ideam_foundation/godot/primitives/`.
 * @note Thread-safety: Mutate on the Godot main thread; compiled POD vectors are lock-free readable.
 */

#include "export.h"
#include "core/primitives/surface_accumulation_core.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Serializable weathering/accumulation profile feeding shaders, decals, and procedural materials.
 */
class IDEAM_FOUNDATION_API SurfaceAccumulationProfile : public godot::Resource {
    GDCLASS(SurfaceAccumulationProfile, godot::Resource)

public:
    enum BlendMode : int32_t {
        BLEND_OVERLAY  = 0,
        BLEND_MULTIPLY = 1,
        BLEND_ADD      = 2,
        BLEND_MAX_MASK = 3
    };

private:
    godot::String profile_name_ = "Default Accumulation";
    godot::Array layers_;

protected:
    static void _bind_methods();

public:
    SurfaceAccumulationProfile() = default;
    ~SurfaceAccumulationProfile() override = default;

    void set_profile_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_profile_name() const { return profile_name_; }

    void set_layers(const godot::Array &p_layers);
    [[nodiscard]] godot::Array get_layers() const { return layers_; }

    /** @brief Adds or updates an accumulation layer entry. */
    void add_layer(
            const godot::StringName &p_name,
            const godot::Vector3 &p_direction = godot::Vector3(0.0f, -1.0f, 0.0f),
            float p_directional_power = 1.0f,
            float p_contact_height_max = 0.0f,
            float p_contact_height_falloff = 1.0f,
            float p_crevice_bias = 0.0f,
            float p_edge_wear_bias = 0.0f,
            float p_intensity = 1.0f,
            float p_min_threshold = 0.0f,
            float p_max_mask = 1.0f,
            int p_blend_mode = BLEND_MAX_MASK,
            const godot::Color &p_tint = godot::Color(0.2f, 0.18f, 0.15f, 1.0f));

    bool remove_layer(const godot::StringName &p_name);
    void clear_layers();
    [[nodiscard]] int get_layer_count() const;

    /** @brief Evaluates a single layer's mask value `[0.0, 1.0]`. */
    [[nodiscard]] float evaluate_layer_mask(
            int p_layer_index,
            const godot::Vector3 &p_normal,
            float p_contact_height,
            float p_crevice_ao = 0.0f,
            float p_edge_curvature = 0.0f) const;

    /** @brief Combines all active layers into one mask value `[0.0, 1.0]`. */
    [[nodiscard]] float evaluate_combined_mask(
            const godot::Vector3 &p_normal,
            float p_contact_height,
            float p_crevice_ao = 0.0f,
            float p_edge_curvature = 0.0f) const;

    /** @brief Compiles active layers into a contiguous `SurfaceAccumulationLayerPOD` vector. */
    [[nodiscard]] std::vector<ideam::core::primitives::SurfaceAccumulationLayerPOD> compile_pods() const;

    /** @brief Creates a starter gravity-weathering preset (top-down rain + bottom-up street grime). */
    static godot::Ref<SurfaceAccumulationProfile> create_gravity_weathering_preset();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::SurfaceAccumulationProfile::BlendMode);
