#pragma once

/**
 * @file light_flicker_profile_resource.h
 * @brief Reusable deterministic light modulation profile (`LightFlickerProfileResource`)
 *        replacing legacy `Flicker_Effect` node/tween scripts with pure DOD `LightModulatorPOD` evaluation.
 *
 * @note Thread-safety: Resource property mutations must occur on the Godot main thread.
 */

#include "export.h"
#include "core/lighting/lighting_common.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Shareable resource describing deterministic flicker, candle, pulse, strobe, or spark behavior.
 */
class IDEAM_PRESENTATION_API LightFlickerProfileResource : public godot::Resource {
    GDCLASS(LightFlickerProfileResource, godot::Resource)

public:
    enum FlickerPattern : int32_t {
        PATTERN_STEADY      = static_cast<int32_t>(core::LightFlickerPattern::STEADY),
        PATTERN_FLICKER     = static_cast<int32_t>(core::LightFlickerPattern::FLICKER),
        PATTERN_CANDLE      = static_cast<int32_t>(core::LightFlickerPattern::CANDLE),
        PATTERN_FLUORESCENT = static_cast<int32_t>(core::LightFlickerPattern::FLUORESCENT),
        PATTERN_PULSE       = static_cast<int32_t>(core::LightFlickerPattern::PULSE),
        PATTERN_STROBE      = static_cast<int32_t>(core::LightFlickerPattern::STROBE),
        PATTERN_SPARK       = static_cast<int32_t>(core::LightFlickerPattern::SPARK)
    };

    enum FlickerPreset : int32_t {
        PRESET_TORCH              = 0,
        PRESET_CANDLE             = 1,
        PRESET_BROKEN_FLUORESCENT = 2,
        PRESET_EMERGENCY_BEACON   = 3,
        PRESET_WELDING_ARC        = 4
    };

private:
    int32_t pattern_             = PATTERN_FLICKER;
    float average_interval_      = 0.08f;
    float min_interval_          = 0.02f;
    float max_interval_          = 0.25f;
    float energy_min_            = 0.75f;
    float energy_max_            = 1.15f;
    bool smooth_interpolation_   = true;

    bool flicker_color_          = false;
    godot::Color color_min_off_  = godot::Color(0.0f, 0.0f, 0.0f, 0.0f);
    godot::Color color_max_off_  = godot::Color(0.08f, 0.04f, 0.01f, 0.0f);

    bool flicker_position_       = false;
    godot::Vector3 pos_min_off_  = godot::Vector3(-0.02f, -0.02f, -0.02f);
    godot::Vector3 pos_max_off_  = godot::Vector3(0.02f, 0.02f, 0.02f);

    uint64_t seed_offset_        = 0ULL;

protected:
    static void _bind_methods();

public:
    LightFlickerProfileResource() = default;
    ~LightFlickerProfileResource() override = default;

    void set_pattern(int32_t p_pattern);
    [[nodiscard]] int32_t get_pattern() const noexcept { return pattern_; }

    void set_average_interval(float p_seconds);
    [[nodiscard]] float get_average_interval() const noexcept { return average_interval_; }

    void set_min_interval(float p_seconds);
    [[nodiscard]] float get_min_interval() const noexcept { return min_interval_; }

    void set_max_interval(float p_seconds);
    [[nodiscard]] float get_max_interval() const noexcept { return max_interval_; }

    void set_energy_min(float p_min);
    [[nodiscard]] float get_energy_min() const noexcept { return energy_min_; }

    void set_energy_max(float p_max);
    [[nodiscard]] float get_energy_max() const noexcept { return energy_max_; }

    void set_smooth_interpolation(bool p_smooth);
    [[nodiscard]] bool get_smooth_interpolation() const noexcept { return smooth_interpolation_; }

    void set_flicker_color(bool p_enabled);
    [[nodiscard]] bool get_flicker_color() const noexcept { return flicker_color_; }

    void set_color_min_offset(const godot::Color &p_offset);
    [[nodiscard]] godot::Color get_color_min_offset() const noexcept { return color_min_off_; }

    void set_color_max_offset(const godot::Color &p_offset);
    [[nodiscard]] godot::Color get_color_max_offset() const noexcept { return color_max_off_; }

    void set_flicker_position(bool p_enabled);
    [[nodiscard]] bool get_flicker_position() const noexcept { return flicker_position_; }

    void set_position_min_offset(const godot::Vector3 &p_offset);
    [[nodiscard]] godot::Vector3 get_position_min_offset() const noexcept { return pos_min_off_; }

    void set_position_max_offset(const godot::Vector3 &p_offset);
    [[nodiscard]] godot::Vector3 get_position_max_offset() const noexcept { return pos_max_off_; }

    void set_seed_offset(int64_t p_seed);
    [[nodiscard]] int64_t get_seed_offset() const noexcept { return static_cast<int64_t>(seed_offset_); }

    /** @brief Populates profile parameters with a curated lighting preset (`PRESET_*`). */
    void apply_preset(int32_t p_preset_id);

    /** @brief Builds a `LightModulatorPOD` initialized from this profile for `p_light_index`. */
    [[nodiscard]] core::LightModulatorPOD to_modulator_pod(uint32_t p_light_index, uint64_t p_base_seed) const noexcept;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::LightFlickerProfileResource::FlickerPattern);
VARIANT_ENUM_CAST(ideam::godot_ext::LightFlickerProfileResource::FlickerPreset);
