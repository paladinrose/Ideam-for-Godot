#include "godot/materials/material_effect_resource.h"

#include <algorithm>

namespace ideam::godot_ext {

void MaterialEffectResource::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(BLEND_PRIORITY);
    BIND_ENUM_CONSTANT(BLEND_ADD);
    BIND_ENUM_CONSTANT(BLEND_AVERAGE);
    BIND_ENUM_CONSTANT(BLEND_PRIORITY_AVERAGE);

    BIND_ENUM_CONSTANT(EASE_LINEAR);
    BIND_ENUM_CONSTANT(EASE_SMOOTHSTEP);
    BIND_ENUM_CONSTANT(EASE_IN);
    BIND_ENUM_CONSTANT(EASE_OUT);
    BIND_ENUM_CONSTANT(EASE_IN_OUT);

    ClassDB::bind_method(D_METHOD("set_effect_name", "name"), &MaterialEffectResource::set_effect_name);
    ClassDB::bind_method(D_METHOD("get_effect_name"), &MaterialEffectResource::get_effect_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "effect_name"), "set_effect_name", "get_effect_name");

    ClassDB::bind_method(D_METHOD("set_priority", "priority"), &MaterialEffectResource::set_priority);
    ClassDB::bind_method(D_METHOD("get_priority"), &MaterialEffectResource::get_priority);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "priority"), "set_priority", "get_priority");

    ClassDB::bind_method(D_METHOD("set_default_value", "value"), &MaterialEffectResource::set_default_value);
    ClassDB::bind_method(D_METHOD("get_default_value"), &MaterialEffectResource::get_default_value);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "default_value", PROPERTY_HINT_RANGE, "0.0,1.0,0.001"),
        "set_default_value",
        "get_default_value"
    );

    ClassDB::bind_method(D_METHOD("set_default_tween_duration", "duration"), &MaterialEffectResource::set_default_tween_duration);
    ClassDB::bind_method(D_METHOD("get_default_tween_duration"), &MaterialEffectResource::get_default_tween_duration);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "default_tween_duration", PROPERTY_HINT_RANGE, "0.0,60.0,0.01,suffix:s"),
        "set_default_tween_duration",
        "get_default_tween_duration"
    );

    ClassDB::bind_method(D_METHOD("set_ease_mode", "mode"), &MaterialEffectResource::set_ease_mode);
    ClassDB::bind_method(D_METHOD("get_ease_mode"), &MaterialEffectResource::get_ease_mode);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "ease_mode", PROPERTY_HINT_ENUM, "Linear:0,Smoothstep:1,EaseIn:2,EaseOut:3,EaseInOut:4"),
        "set_ease_mode",
        "get_ease_mode"
    );

    ClassDB::bind_method(D_METHOD("set_loop", "loop"), &MaterialEffectResource::set_loop);
    ClassDB::bind_method(D_METHOD("get_loop"), &MaterialEffectResource::get_loop);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "loop"), "set_loop", "get_loop");

    ClassDB::bind_method(D_METHOD("set_ping_pong", "ping_pong"), &MaterialEffectResource::set_ping_pong);
    ClassDB::bind_method(D_METHOD("get_ping_pong"), &MaterialEffectResource::get_ping_pong);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "ping_pong"), "set_ping_pong", "get_ping_pong");

    ClassDB::bind_method(D_METHOD("set_float_blend_mode", "mode"), &MaterialEffectResource::set_float_blend_mode);
    ClassDB::bind_method(D_METHOD("get_float_blend_mode"), &MaterialEffectResource::get_float_blend_mode);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "float_blend_mode", PROPERTY_HINT_ENUM, "Priority:0,Add:1,Average:2,PriorityAverage:3"),
        "set_float_blend_mode",
        "get_float_blend_mode"
    );

    ClassDB::bind_method(D_METHOD("set_color_blend_mode", "mode"), &MaterialEffectResource::set_color_blend_mode);
    ClassDB::bind_method(D_METHOD("get_color_blend_mode"), &MaterialEffectResource::get_color_blend_mode);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "color_blend_mode", PROPERTY_HINT_ENUM, "Priority:0,Add:1,Average:2,PriorityAverage:3"),
        "set_color_blend_mode",
        "get_color_blend_mode"
    );

    ClassDB::bind_method(D_METHOD("set_float_targets", "targets"), &MaterialEffectResource::set_float_targets);
    ClassDB::bind_method(D_METHOD("get_float_targets"), &MaterialEffectResource::get_float_targets);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "float_targets"), "set_float_targets", "get_float_targets");

    ClassDB::bind_method(D_METHOD("set_float_curves", "curves"), &MaterialEffectResource::set_float_curves);
    ClassDB::bind_method(D_METHOD("get_float_curves"), &MaterialEffectResource::get_float_curves);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "float_curves", PROPERTY_HINT_ARRAY_TYPE, "Curve"),
        "set_float_curves",
        "get_float_curves"
    );

    ClassDB::bind_method(D_METHOD("set_color_targets", "targets"), &MaterialEffectResource::set_color_targets);
    ClassDB::bind_method(D_METHOD("get_color_targets"), &MaterialEffectResource::get_color_targets);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "color_targets"), "set_color_targets", "get_color_targets");

    ClassDB::bind_method(D_METHOD("set_color_gradients", "gradients"), &MaterialEffectResource::set_color_gradients);
    ClassDB::bind_method(D_METHOD("get_color_gradients"), &MaterialEffectResource::get_color_gradients);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "color_gradients", PROPERTY_HINT_ARRAY_TYPE, "Gradient"),
        "set_color_gradients",
        "get_color_gradients"
    );

    ClassDB::bind_method(D_METHOD("set_bool_targets", "targets"), &MaterialEffectResource::set_bool_targets);
    ClassDB::bind_method(D_METHOD("get_bool_targets"), &MaterialEffectResource::get_bool_targets);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "bool_targets"), "set_bool_targets", "get_bool_targets");

    ClassDB::bind_method(D_METHOD("set_bool_curves", "curves"), &MaterialEffectResource::set_bool_curves);
    ClassDB::bind_method(D_METHOD("get_bool_curves"), &MaterialEffectResource::get_bool_curves);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "bool_curves", PROPERTY_HINT_ARRAY_TYPE, "Curve"),
        "set_bool_curves",
        "get_bool_curves"
    );

    ClassDB::bind_method(D_METHOD("set_bool_cutoffs", "cutoffs"), &MaterialEffectResource::set_bool_cutoffs);
    ClassDB::bind_method(D_METHOD("get_bool_cutoffs"), &MaterialEffectResource::get_bool_cutoffs);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "bool_cutoffs"), "set_bool_cutoffs", "get_bool_cutoffs");

    ClassDB::bind_method(D_METHOD("set_texture_targets", "targets"), &MaterialEffectResource::set_texture_targets);
    ClassDB::bind_method(D_METHOD("get_texture_targets"), &MaterialEffectResource::get_texture_targets);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "texture_targets"), "set_texture_targets", "get_texture_targets");

    ClassDB::bind_method(D_METHOD("set_texture_sources", "textures"), &MaterialEffectResource::set_texture_sources);
    ClassDB::bind_method(D_METHOD("get_texture_sources"), &MaterialEffectResource::get_texture_sources);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "texture_sources", PROPERTY_HINT_ARRAY_TYPE, "Texture2D"),
        "set_texture_sources",
        "get_texture_sources"
    );

    ClassDB::bind_method(
        D_METHOD("add_float_channel", "target_name", "curve"),
        &MaterialEffectResource::add_float_channel,
        DEFVAL(Ref<Curve>())
    );
    ClassDB::bind_method(D_METHOD("add_color_channel", "target_name", "gradient"), &MaterialEffectResource::add_color_channel);
    ClassDB::bind_method(
        D_METHOD("add_bool_channel", "target_name", "curve", "cutoff"),
        &MaterialEffectResource::add_bool_channel,
        DEFVAL(Ref<Curve>()),
        DEFVAL(0.5f)
    );
    ClassDB::bind_method(D_METHOD("add_texture_channel", "target_name", "texture"), &MaterialEffectResource::add_texture_channel);
    ClassDB::bind_method(D_METHOD("clear_channels"), &MaterialEffectResource::clear_channels);

    ClassDB::bind_method(D_METHOD("sample_float", "index", "t"), &MaterialEffectResource::sample_float);
    ClassDB::bind_method(D_METHOD("sample_color", "index", "t"), &MaterialEffectResource::sample_color);
    ClassDB::bind_method(D_METHOD("sample_bool", "index", "t"), &MaterialEffectResource::sample_bool);
    ClassDB::bind_method(D_METHOD("sample_texture", "index"), &MaterialEffectResource::sample_texture);

    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("create_gradient_recolor_effect", "gradient", "target_albedo", "target_emission"),
        &MaterialEffectResource::create_gradient_recolor_effect,
        DEFVAL(true),
        DEFVAL(false)
    );
}

void MaterialEffectResource::set_effect_name(const godot::StringName &p_name) {
    if (effect_name_ == p_name) return;
    effect_name_ = p_name;
    emit_changed();
}

void MaterialEffectResource::set_priority(int32_t p_priority) {
    if (priority_ == p_priority) return;
    priority_ = p_priority;
    emit_changed();
}

void MaterialEffectResource::set_default_value(float p_value) {
    const float clamped = std::clamp(p_value, 0.0f, 1.0f);
    if (default_value_ == clamped) return;
    default_value_ = clamped;
    emit_changed();
}

void MaterialEffectResource::set_default_tween_duration(float p_duration) {
    const float clamped = std::max(0.0f, p_duration);
    if (default_tween_duration_ == clamped) return;
    default_tween_duration_ = clamped;
    emit_changed();
}

void MaterialEffectResource::set_ease_mode(int32_t p_mode) {
    const int32_t clamped = std::clamp<int32_t>(p_mode, EASE_LINEAR, EASE_IN_OUT);
    if (ease_mode_ == clamped) return;
    ease_mode_ = clamped;
    emit_changed();
}

void MaterialEffectResource::set_loop(bool p_loop) {
    if (loop_ == p_loop) return;
    loop_ = p_loop;
    emit_changed();
}

void MaterialEffectResource::set_ping_pong(bool p_ping_pong) {
    if (ping_pong_ == p_ping_pong) return;
    ping_pong_ = p_ping_pong;
    emit_changed();
}

void MaterialEffectResource::set_float_blend_mode(int32_t p_mode) {
    const int32_t clamped = std::clamp<int32_t>(p_mode, BLEND_PRIORITY, BLEND_PRIORITY_AVERAGE);
    if (float_blend_mode_ == clamped) return;
    float_blend_mode_ = clamped;
    emit_changed();
}

void MaterialEffectResource::set_color_blend_mode(int32_t p_mode) {
    const int32_t clamped = std::clamp<int32_t>(p_mode, BLEND_PRIORITY, BLEND_PRIORITY_AVERAGE);
    if (color_blend_mode_ == clamped) return;
    color_blend_mode_ = clamped;
    emit_changed();
}

void MaterialEffectResource::set_float_targets(const godot::PackedStringArray &p_targets) {
    float_targets_ = p_targets;
    emit_changed();
}

void MaterialEffectResource::set_float_curves(const godot::TypedArray<godot::Curve> &p_curves) {
    float_curves_ = p_curves;
    emit_changed();
}

void MaterialEffectResource::set_color_targets(const godot::PackedStringArray &p_targets) {
    color_targets_ = p_targets;
    emit_changed();
}

void MaterialEffectResource::set_color_gradients(const godot::TypedArray<godot::Gradient> &p_gradients) {
    color_gradients_ = p_gradients;
    emit_changed();
}

void MaterialEffectResource::set_bool_targets(const godot::PackedStringArray &p_targets) {
    bool_targets_ = p_targets;
    emit_changed();
}

void MaterialEffectResource::set_bool_curves(const godot::TypedArray<godot::Curve> &p_curves) {
    bool_curves_ = p_curves;
    emit_changed();
}

void MaterialEffectResource::set_bool_cutoffs(const godot::PackedFloat32Array &p_cutoffs) {
    bool_cutoffs_ = p_cutoffs;
    emit_changed();
}

void MaterialEffectResource::set_texture_targets(const godot::PackedStringArray &p_targets) {
    texture_targets_ = p_targets;
    emit_changed();
}

void MaterialEffectResource::set_texture_sources(const godot::TypedArray<godot::Texture2D> &p_textures) {
    texture_sources_ = p_textures;
    emit_changed();
}

void MaterialEffectResource::add_float_channel(const godot::String &p_target_name, const godot::Ref<godot::Curve> &p_curve) {
    if (p_target_name.is_empty()) return;
    float_targets_.append(p_target_name);
    float_curves_.append(p_curve);
    emit_changed();
}

void MaterialEffectResource::add_color_channel(const godot::String &p_target_name, const godot::Ref<godot::Gradient> &p_gradient) {
    if (p_target_name.is_empty()) return;
    color_targets_.append(p_target_name);
    color_gradients_.append(p_gradient);
    emit_changed();
}

void MaterialEffectResource::add_bool_channel(
    const godot::String &p_target_name,
    const godot::Ref<godot::Curve> &p_curve,
    float p_cutoff
) {
    if (p_target_name.is_empty()) return;
    bool_targets_.append(p_target_name);
    bool_curves_.append(p_curve);
    bool_cutoffs_.append(p_cutoff);
    emit_changed();
}

void MaterialEffectResource::add_texture_channel(
    const godot::String &p_target_name,
    const godot::Ref<godot::Texture2D> &p_texture
) {
    if (p_target_name.is_empty()) return;
    texture_targets_.append(p_target_name);
    texture_sources_.append(p_texture);
    emit_changed();
}

void MaterialEffectResource::clear_channels() {
    float_targets_.clear();
    float_curves_.clear();
    color_targets_.clear();
    color_gradients_.clear();
    bool_targets_.clear();
    bool_curves_.clear();
    bool_cutoffs_.clear();
    texture_targets_.clear();
    texture_sources_.clear();
    emit_changed();
}

float MaterialEffectResource::sample_float(int32_t p_index, float p_t) const {
    const float t = std::clamp(p_t, 0.0f, 1.0f);
    if (p_index >= 0 && p_index < float_curves_.size()) {
        const godot::Ref<godot::Curve> curve = float_curves_[p_index];
        if (curve.is_valid()) {
            return curve->sample_baked(t);
        }
    }
    return t;
}

godot::Color MaterialEffectResource::sample_color(int32_t p_index, float p_t) const {
    const float t = std::clamp(p_t, 0.0f, 1.0f);
    if (p_index >= 0 && p_index < color_gradients_.size()) {
        const godot::Ref<godot::Gradient> grad = color_gradients_[p_index];
        if (grad.is_valid()) {
            return grad->sample(t);
        }
    }
    return godot::Color(1.0f, 1.0f, 1.0f, 1.0f);
}

bool MaterialEffectResource::sample_bool(int32_t p_index, float p_t) const {
    const float t      = std::clamp(p_t, 0.0f, 1.0f);
    const float cutoff = (p_index >= 0 && p_index < bool_cutoffs_.size()) ? bool_cutoffs_[p_index] : 0.5f;
    float val          = t;
    if (p_index >= 0 && p_index < bool_curves_.size()) {
        const godot::Ref<godot::Curve> curve = bool_curves_[p_index];
        if (curve.is_valid()) {
            val = curve->sample_baked(t);
        }
    }
    return val >= cutoff;
}

godot::Ref<godot::Texture2D> MaterialEffectResource::sample_texture(int32_t p_index) const {
    if (p_index >= 0 && p_index < texture_sources_.size()) {
        return texture_sources_[p_index];
    }
    return {};
}

godot::Ref<MaterialEffectResource> MaterialEffectResource::create_gradient_recolor_effect(
    const godot::Ref<godot::Gradient> &p_gradient,
    bool p_target_albedo,
    bool p_target_emission
) {
    godot::Ref<MaterialEffectResource> fx;
    fx.instantiate();
    fx->set_effect_name(godot::StringName("GradientRecolor"));
    if (p_target_albedo) {
        fx->add_color_channel("albedo_color", p_gradient);
    }
    if (p_target_emission) {
        fx->add_color_channel("emission", p_gradient);
    }
    return fx;
}

} // namespace ideam::godot_ext
