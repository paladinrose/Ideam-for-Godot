#pragma once

/**
 * @file material_effect_resource.h
 * @brief Reusable curve/gradient/texture channel mapping asset (`MaterialEffectResource`)
 *        for `MaterialFX` dynamic property tweening.
 *
 * Replaces the legacy per-Node `Material_Effect` script with a lightweight shareable
 * `godot::Resource` whose channels are evaluated and blended in contiguous DOD arrays.
 *
 * @note Thread-safety: Resource mutations and `Curve`/`Gradient` sampling must occur on
 *       the Godot main thread.
 */

#include "export.h"
#include "core/materials/materials_common.h"

#include <godot_cpp/classes/curve.hpp>
#include <godot_cpp/classes/gradient.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Serializable multi-channel material effect curve/gradient definition.
 */
class IDEAM_PRESENTATION_API MaterialEffectResource : public godot::Resource {
    GDCLASS(MaterialEffectResource, godot::Resource)

public:
    enum BlendMode : int32_t {
        BLEND_PRIORITY         = static_cast<int32_t>(core::MaterialBlendMode::PRIORITY),
        BLEND_ADD              = static_cast<int32_t>(core::MaterialBlendMode::ADD),
        BLEND_AVERAGE          = static_cast<int32_t>(core::MaterialBlendMode::AVERAGE),
        BLEND_PRIORITY_AVERAGE = static_cast<int32_t>(core::MaterialBlendMode::PRIORITY_AVERAGE)
    };

    enum EaseMode : int32_t {
        EASE_LINEAR      = static_cast<int32_t>(core::MaterialTrackEaseMode::LINEAR),
        EASE_SMOOTHSTEP  = static_cast<int32_t>(core::MaterialTrackEaseMode::SMOOTHSTEP),
        EASE_IN          = static_cast<int32_t>(core::MaterialTrackEaseMode::EASE_IN),
        EASE_OUT         = static_cast<int32_t>(core::MaterialTrackEaseMode::EASE_OUT),
        EASE_IN_OUT      = static_cast<int32_t>(core::MaterialTrackEaseMode::EASE_IN_OUT)
    };

private:
    godot::StringName effect_name_ = godot::StringName("MaterialEffect");
    int32_t priority_              = 0;
    float default_value_           = 0.0f;
    float default_tween_duration_  = 0.1f;
    int32_t ease_mode_             = EASE_SMOOTHSTEP;
    bool loop_                     = false;
    bool ping_pong_                = false;
    int32_t float_blend_mode_      = BLEND_PRIORITY;
    int32_t color_blend_mode_      = BLEND_PRIORITY;

    godot::PackedStringArray float_targets_;
    godot::TypedArray<godot::Curve> float_curves_;

    godot::PackedStringArray color_targets_;
    godot::TypedArray<godot::Gradient> color_gradients_;

    godot::PackedStringArray bool_targets_;
    godot::TypedArray<godot::Curve> bool_curves_;
    godot::PackedFloat32Array bool_cutoffs_;

    godot::PackedStringArray texture_targets_;
    godot::TypedArray<godot::Texture2D> texture_sources_;

protected:
    static void _bind_methods();

public:
    MaterialEffectResource() = default;
    ~MaterialEffectResource() override = default;

    void set_effect_name(const godot::StringName &p_name);
    [[nodiscard]] godot::StringName get_effect_name() const { return effect_name_; }

    void set_priority(int32_t p_priority);
    [[nodiscard]] int32_t get_priority() const noexcept { return priority_; }

    void set_default_value(float p_value);
    [[nodiscard]] float get_default_value() const noexcept { return default_value_; }

    void set_default_tween_duration(float p_duration);
    [[nodiscard]] float get_default_tween_duration() const noexcept { return default_tween_duration_; }

    void set_ease_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_ease_mode() const noexcept { return ease_mode_; }

    void set_loop(bool p_loop);
    [[nodiscard]] bool get_loop() const noexcept { return loop_; }

    void set_ping_pong(bool p_ping_pong);
    [[nodiscard]] bool get_ping_pong() const noexcept { return ping_pong_; }

    void set_float_blend_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_float_blend_mode() const noexcept { return float_blend_mode_; }

    void set_color_blend_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_color_blend_mode() const noexcept { return color_blend_mode_; }

    void set_float_targets(const godot::PackedStringArray &p_targets);
    [[nodiscard]] godot::PackedStringArray get_float_targets() const { return float_targets_; }

    void set_float_curves(const godot::TypedArray<godot::Curve> &p_curves);
    [[nodiscard]] godot::TypedArray<godot::Curve> get_float_curves() const { return float_curves_; }

    void set_color_targets(const godot::PackedStringArray &p_targets);
    [[nodiscard]] godot::PackedStringArray get_color_targets() const { return color_targets_; }

    void set_color_gradients(const godot::TypedArray<godot::Gradient> &p_gradients);
    [[nodiscard]] godot::TypedArray<godot::Gradient> get_color_gradients() const { return color_gradients_; }

    void set_bool_targets(const godot::PackedStringArray &p_targets);
    [[nodiscard]] godot::PackedStringArray get_bool_targets() const { return bool_targets_; }

    void set_bool_curves(const godot::TypedArray<godot::Curve> &p_curves);
    [[nodiscard]] godot::TypedArray<godot::Curve> get_bool_curves() const { return bool_curves_; }

    void set_bool_cutoffs(const godot::PackedFloat32Array &p_cutoffs);
    [[nodiscard]] godot::PackedFloat32Array get_bool_cutoffs() const { return bool_cutoffs_; }

    void set_texture_targets(const godot::PackedStringArray &p_targets);
    [[nodiscard]] godot::PackedStringArray get_texture_targets() const { return texture_targets_; }

    void set_texture_sources(const godot::TypedArray<godot::Texture2D> &p_textures);
    [[nodiscard]] godot::TypedArray<godot::Texture2D> get_texture_sources() const { return texture_sources_; }

    /** @brief Appends a float parameter channel driven by `p_curve` (linear ramp if null). */
    void add_float_channel(const godot::String &p_target_name, const godot::Ref<godot::Curve> &p_curve = godot::Ref<godot::Curve>());

    /** @brief Appends a color parameter channel driven by `p_gradient`. */
    void add_color_channel(const godot::String &p_target_name, const godot::Ref<godot::Gradient> &p_gradient);

    /** @brief Appends a boolean parameter channel thresholded at `sample(t) >= p_cutoff`. */
    void add_bool_channel(
        const godot::String &p_target_name,
        const godot::Ref<godot::Curve> &p_curve = godot::Ref<godot::Curve>(),
        float p_cutoff = 0.5f
    );

    /** @brief Appends a texture parameter override bound while this effect is active. */
    void add_texture_channel(const godot::String &p_target_name, const godot::Ref<godot::Texture2D> &p_texture);

    /** @brief Clears all float, color, bool, and texture channel bindings. */
    void clear_channels();

    /** @brief Samples float channel `p_index` at normalized progress `p_t`. */
    [[nodiscard]] float sample_float(int32_t p_index, float p_t) const;

    /** @brief Samples color channel `p_index` at normalized progress `p_t`. */
    [[nodiscard]] godot::Color sample_color(int32_t p_index, float p_t) const;

    /** @brief Samples bool channel `p_index` at normalized progress `p_t`. */
    [[nodiscard]] bool sample_bool(int32_t p_index, float p_t) const;

    /** @brief Returns the texture bound to texture channel `p_index`, if valid. */
    [[nodiscard]] godot::Ref<godot::Texture2D> sample_texture(int32_t p_index) const;

    /**
     * @brief Factory building a gradient recolor effect targeting `albedo_color` and/or `emission`.
     */
    [[nodiscard]] static godot::Ref<MaterialEffectResource> create_gradient_recolor_effect(
        const godot::Ref<godot::Gradient> &p_gradient,
        bool p_target_albedo = true,
        bool p_target_emission = false
    );
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::MaterialEffectResource::BlendMode);
VARIANT_ENUM_CAST(ideam::godot_ext::MaterialEffectResource::EaseMode);
