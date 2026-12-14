#include "godot/lighting/light_flicker_profile_resource.h"

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

void LightFlickerProfileResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_pattern", "pattern"), &LightFlickerProfileResource::set_pattern);
    ClassDB::bind_method(D_METHOD("get_pattern"), &LightFlickerProfileResource::get_pattern);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "pattern", PROPERTY_HINT_ENUM, "Steady:0,Flicker:1,Candle:2,Fluorescent:3,Pulse:4,Strobe:5,Spark:6"),
        "set_pattern",
        "get_pattern"
    );

    ClassDB::bind_method(D_METHOD("set_average_interval", "seconds"), &LightFlickerProfileResource::set_average_interval);
    ClassDB::bind_method(D_METHOD("get_average_interval"), &LightFlickerProfileResource::get_average_interval);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "average_interval", PROPERTY_HINT_RANGE, "0.005,10.0,0.005"), "set_average_interval", "get_average_interval");

    ClassDB::bind_method(D_METHOD("set_min_interval", "seconds"), &LightFlickerProfileResource::set_min_interval);
    ClassDB::bind_method(D_METHOD("get_min_interval"), &LightFlickerProfileResource::get_min_interval);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_interval", PROPERTY_HINT_RANGE, "0.005,10.0,0.005"), "set_min_interval", "get_min_interval");

    ClassDB::bind_method(D_METHOD("set_max_interval", "seconds"), &LightFlickerProfileResource::set_max_interval);
    ClassDB::bind_method(D_METHOD("get_max_interval"), &LightFlickerProfileResource::get_max_interval);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_interval", PROPERTY_HINT_RANGE, "0.005,10.0,0.005"), "set_max_interval", "get_max_interval");

    ClassDB::bind_method(D_METHOD("set_energy_min", "energy_min"), &LightFlickerProfileResource::set_energy_min);
    ClassDB::bind_method(D_METHOD("get_energy_min"), &LightFlickerProfileResource::get_energy_min);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "energy_min", PROPERTY_HINT_RANGE, "0.0,4.0,0.01"), "set_energy_min", "get_energy_min");

    ClassDB::bind_method(D_METHOD("set_energy_max", "energy_max"), &LightFlickerProfileResource::set_energy_max);
    ClassDB::bind_method(D_METHOD("get_energy_max"), &LightFlickerProfileResource::get_energy_max);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "energy_max", PROPERTY_HINT_RANGE, "0.0,4.0,0.01"), "set_energy_max", "get_energy_max");

    ClassDB::bind_method(D_METHOD("set_smooth_interpolation", "smooth"), &LightFlickerProfileResource::set_smooth_interpolation);
    ClassDB::bind_method(D_METHOD("get_smooth_interpolation"), &LightFlickerProfileResource::get_smooth_interpolation);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "smooth_interpolation"), "set_smooth_interpolation", "get_smooth_interpolation");

    ADD_GROUP("Color & Position Jitter", "");
    ClassDB::bind_method(D_METHOD("set_flicker_color", "enabled"), &LightFlickerProfileResource::set_flicker_color);
    ClassDB::bind_method(D_METHOD("get_flicker_color"), &LightFlickerProfileResource::get_flicker_color);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "flicker_color"), "set_flicker_color", "get_flicker_color");

    ClassDB::bind_method(D_METHOD("set_color_min_offset", "offset"), &LightFlickerProfileResource::set_color_min_offset);
    ClassDB::bind_method(D_METHOD("get_color_min_offset"), &LightFlickerProfileResource::get_color_min_offset);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "color_min_offset"), "set_color_min_offset", "get_color_min_offset");

    ClassDB::bind_method(D_METHOD("set_color_max_offset", "offset"), &LightFlickerProfileResource::set_color_max_offset);
    ClassDB::bind_method(D_METHOD("get_color_max_offset"), &LightFlickerProfileResource::get_color_max_offset);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "color_max_offset"), "set_color_max_offset", "get_color_max_offset");

    ClassDB::bind_method(D_METHOD("set_flicker_position", "enabled"), &LightFlickerProfileResource::set_flicker_position);
    ClassDB::bind_method(D_METHOD("get_flicker_position"), &LightFlickerProfileResource::get_flicker_position);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "flicker_position"), "set_flicker_position", "get_flicker_position");

    ClassDB::bind_method(D_METHOD("set_position_min_offset", "offset"), &LightFlickerProfileResource::set_position_min_offset);
    ClassDB::bind_method(D_METHOD("get_position_min_offset"), &LightFlickerProfileResource::get_position_min_offset);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "position_min_offset"), "set_position_min_offset", "get_position_min_offset");

    ClassDB::bind_method(D_METHOD("set_position_max_offset", "offset"), &LightFlickerProfileResource::set_position_max_offset);
    ClassDB::bind_method(D_METHOD("get_position_max_offset"), &LightFlickerProfileResource::get_position_max_offset);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "position_max_offset"), "set_position_max_offset", "get_position_max_offset");

    ClassDB::bind_method(D_METHOD("set_seed_offset", "seed"), &LightFlickerProfileResource::set_seed_offset);
    ClassDB::bind_method(D_METHOD("get_seed_offset"), &LightFlickerProfileResource::get_seed_offset);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "seed_offset"), "set_seed_offset", "get_seed_offset");

    ClassDB::bind_method(D_METHOD("apply_preset", "preset_id"), &LightFlickerProfileResource::apply_preset);

    BIND_ENUM_CONSTANT(PATTERN_STEADY);
    BIND_ENUM_CONSTANT(PATTERN_FLICKER);
    BIND_ENUM_CONSTANT(PATTERN_CANDLE);
    BIND_ENUM_CONSTANT(PATTERN_FLUORESCENT);
    BIND_ENUM_CONSTANT(PATTERN_PULSE);
    BIND_ENUM_CONSTANT(PATTERN_STROBE);
    BIND_ENUM_CONSTANT(PATTERN_SPARK);

    BIND_ENUM_CONSTANT(PRESET_TORCH);
    BIND_ENUM_CONSTANT(PRESET_CANDLE);
    BIND_ENUM_CONSTANT(PRESET_BROKEN_FLUORESCENT);
    BIND_ENUM_CONSTANT(PRESET_EMERGENCY_BEACON);
    BIND_ENUM_CONSTANT(PRESET_WELDING_ARC);
}

void LightFlickerProfileResource::set_pattern(int32_t p_pattern) {
    pattern_ = std::clamp(p_pattern, static_cast<int32_t>(PATTERN_STEADY), static_cast<int32_t>(PATTERN_SPARK));
    emit_changed();
}

void LightFlickerProfileResource::set_average_interval(float p_seconds) {
    average_interval_ = std::max(0.005f, p_seconds);
    emit_changed();
}

void LightFlickerProfileResource::set_min_interval(float p_seconds) {
    min_interval_ = std::max(0.005f, p_seconds);
    emit_changed();
}

void LightFlickerProfileResource::set_max_interval(float p_seconds) {
    max_interval_ = std::max(min_interval_, p_seconds);
    emit_changed();
}

void LightFlickerProfileResource::set_energy_min(float p_min) {
    energy_min_ = std::max(0.0f, p_min);
    emit_changed();
}

void LightFlickerProfileResource::set_energy_max(float p_max) {
    energy_max_ = std::max(0.0f, p_max);
    emit_changed();
}

void LightFlickerProfileResource::set_smooth_interpolation(bool p_smooth) {
    smooth_interpolation_ = p_smooth;
    emit_changed();
}

void LightFlickerProfileResource::set_flicker_color(bool p_enabled) {
    flicker_color_ = p_enabled;
    emit_changed();
}

void LightFlickerProfileResource::set_color_min_offset(const godot::Color &p_offset) {
    color_min_off_ = p_offset;
    emit_changed();
}

void LightFlickerProfileResource::set_color_max_offset(const godot::Color &p_offset) {
    color_max_off_ = p_offset;
    emit_changed();
}

void LightFlickerProfileResource::set_flicker_position(bool p_enabled) {
    flicker_position_ = p_enabled;
    emit_changed();
}

void LightFlickerProfileResource::set_position_min_offset(const godot::Vector3 &p_offset) {
    pos_min_off_ = p_offset;
    emit_changed();
}

void LightFlickerProfileResource::set_position_max_offset(const godot::Vector3 &p_offset) {
    pos_max_off_ = p_offset;
    emit_changed();
}

void LightFlickerProfileResource::set_seed_offset(int64_t p_seed) {
    seed_offset_ = static_cast<uint64_t>(p_seed);
    emit_changed();
}

void LightFlickerProfileResource::apply_preset(int32_t p_preset_id) {
    switch (p_preset_id) {
        case PRESET_TORCH:
            pattern_              = PATTERN_FLICKER;
            average_interval_     = 0.08f;
            min_interval_         = 0.03f;
            max_interval_         = 0.16f;
            energy_min_           = 0.72f;
            energy_max_           = 1.22f;
            smooth_interpolation_ = true;
            flicker_color_        = true;
            color_min_off_        = godot::Color(-0.04f, -0.04f, -0.02f, 0.0f);
            color_max_off_        = godot::Color(0.10f, 0.05f, 0.0f, 0.0f);
            flicker_position_     = true;
            pos_min_off_          = godot::Vector3(-0.03f, -0.02f, -0.03f);
            pos_max_off_          = godot::Vector3(0.03f, 0.04f, 0.03f);
            break;
        case PRESET_CANDLE:
            pattern_              = PATTERN_CANDLE;
            average_interval_     = 0.12f;
            min_interval_         = 0.05f;
            max_interval_         = 0.25f;
            energy_min_           = 0.85f;
            energy_max_           = 1.10f;
            smooth_interpolation_ = true;
            flicker_color_        = true;
            color_min_off_        = godot::Color(-0.02f, -0.02f, 0.0f, 0.0f);
            color_max_off_        = godot::Color(0.05f, 0.02f, 0.0f, 0.0f);
            flicker_position_     = true;
            pos_min_off_          = godot::Vector3(-0.01f, -0.01f, -0.01f);
            pos_max_off_          = godot::Vector3(0.01f, 0.015f, 0.01f);
            break;
        case PRESET_BROKEN_FLUORESCENT:
            pattern_              = PATTERN_FLUORESCENT;
            average_interval_     = 0.06f;
            min_interval_         = 0.02f;
            max_interval_         = 0.35f;
            energy_min_           = 0.15f;
            energy_max_           = 1.0f;
            smooth_interpolation_ = false;
            flicker_color_        = false;
            flicker_position_     = false;
            break;
        case PRESET_EMERGENCY_BEACON:
            pattern_              = PATTERN_PULSE;
            average_interval_     = 0.80f;
            min_interval_         = 0.80f;
            max_interval_         = 0.80f;
            energy_min_           = 0.05f;
            energy_max_           = 1.50f;
            smooth_interpolation_ = true;
            flicker_color_        = false;
            flicker_position_     = false;
            break;
        case PRESET_WELDING_ARC:
            pattern_              = PATTERN_SPARK;
            average_interval_     = 0.09f;
            min_interval_         = 0.03f;
            max_interval_         = 0.18f;
            energy_min_           = 0.10f;
            energy_max_           = 2.20f;
            smooth_interpolation_ = false;
            flicker_color_        = true;
            color_min_off_        = godot::Color(0.0f, 0.0f, 0.0f, 0.0f);
            color_max_off_        = godot::Color(0.0f, 0.08f, 0.18f, 0.0f);
            flicker_position_     = false;
            break;
        default:
            break;
    }
    emit_changed();
}

core::LightModulatorPOD LightFlickerProfileResource::to_modulator_pod(
    uint32_t p_light_index,
    uint64_t p_base_seed
) const noexcept {
    core::LightModulatorPOD mod{};
    const uint64_t combined_seed = p_base_seed ^ seed_offset_ ^ (static_cast<uint64_t>(p_light_index) * 0x9E3779B97F4A7C15ULL);
    mod.seed_state       = (combined_seed != 0ULL) ? combined_seed : core::SeedStreamPOD::kDefaultSeed;
    mod.light_index      = p_light_index;
    mod.pattern          = static_cast<core::LightFlickerPattern>(pattern_);
    mod.segment_duration = std::max(0.005f, average_interval_);
    mod.min_duration     = std::max(0.005f, min_interval_);
    mod.max_duration     = std::max(mod.min_duration, max_interval_);
    mod.energy_min       = std::max(0.0f, energy_min_);
    mod.energy_max       = std::max(0.0f, energy_max_);
    mod.from_energy      = 1.0f;
    mod.to_energy        = 1.0f;
    mod.current_energy   = 1.0f;

    const float c_amp = std::max({
        std::fabs(color_max_off_.r), std::fabs(color_max_off_.g), std::fabs(color_max_off_.b),
        std::fabs(color_min_off_.r), std::fabs(color_min_off_.g), std::fabs(color_min_off_.b)
    });
    const float p_amp = std::max({
        std::fabs(pos_max_off_.x), std::fabs(pos_max_off_.y), std::fabs(pos_max_off_.z),
        std::fabs(pos_min_off_.x), std::fabs(pos_min_off_.y), std::fabs(pos_min_off_.z)
    });

    mod.color_jitter_amp    = flicker_color_ ? c_amp : 0.0f;
    mod.position_jitter_amp = flicker_position_ ? p_amp : 0.0f;

    uint32_t flags = core::light_modulator_flags::ENABLED;
    if (smooth_interpolation_) flags |= core::light_modulator_flags::SMOOTH_INTERP;
    if (flicker_color_)        flags |= core::light_modulator_flags::FLICKER_COLOR;
    if (flicker_position_)     flags |= core::light_modulator_flags::FLICKER_POSITION;
    mod.flags = flags;
    return mod;
}

} // namespace ideam::godot_ext
