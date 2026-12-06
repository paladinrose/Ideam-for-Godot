#include "godot/vr/spatial_divergence_profile.h"

#include <godot_cpp/variant/string.hpp>

#include <algorithm>

using namespace godot;

namespace ideam::godot_ext {

void SpatialDivergenceProfile::_bind_methods() {
    BIND_ENUM_CONSTANT(DIVERGENCE_METRIC_LINEAR_DISTANCE);
    BIND_ENUM_CONSTANT(DIVERGENCE_METRIC_ANGULAR_RADIANS);
    BIND_ENUM_CONSTANT(DIVERGENCE_METRIC_COMBINED_WEIGHTED);

    ClassDB::bind_method(D_METHOD("set_metric_mode", "mode"), &SpatialDivergenceProfile::set_metric_mode);
    ClassDB::bind_method(D_METHOD("get_metric_mode"), &SpatialDivergenceProfile::get_metric_mode);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "metric_mode", PROPERTY_HINT_ENUM, "Linear Distance,Angular Radians,Combined Weighted"),
        "set_metric_mode",
        "get_metric_mode"
    );

    ClassDB::bind_method(D_METHOD("set_min_threshold", "threshold"), &SpatialDivergenceProfile::set_min_threshold);
    ClassDB::bind_method(D_METHOD("get_min_threshold"), &SpatialDivergenceProfile::get_min_threshold);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "min_threshold", PROPERTY_HINT_RANGE, "0.0,10.0,0.005,suffix:m"),
        "set_min_threshold",
        "get_min_threshold"
    );

    ClassDB::bind_method(D_METHOD("set_upper_limit", "limit"), &SpatialDivergenceProfile::set_upper_limit);
    ClassDB::bind_method(D_METHOD("get_upper_limit"), &SpatialDivergenceProfile::get_upper_limit);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "upper_limit", PROPERTY_HINT_RANGE, "0.01,20.0,0.01,suffix:m"),
        "set_upper_limit",
        "get_upper_limit"
    );

    ClassDB::bind_method(D_METHOD("set_upper_limit_dwell_sec", "seconds"), &SpatialDivergenceProfile::set_upper_limit_dwell_sec);
    ClassDB::bind_method(D_METHOD("get_upper_limit_dwell_sec"), &SpatialDivergenceProfile::get_upper_limit_dwell_sec);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "upper_limit_dwell_sec", PROPERTY_HINT_RANGE, "0.0,5.0,0.01,suffix:s"),
        "set_upper_limit_dwell_sec",
        "get_upper_limit_dwell_sec"
    );

    ClassDB::bind_method(D_METHOD("set_hysteresis_margin", "margin"), &SpatialDivergenceProfile::set_hysteresis_margin);
    ClassDB::bind_method(D_METHOD("get_hysteresis_margin"), &SpatialDivergenceProfile::get_hysteresis_margin);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "hysteresis_margin", PROPERTY_HINT_RANGE, "0.0,1.0,0.002,suffix:m"),
        "set_hysteresis_margin",
        "get_hysteresis_margin"
    );

    ClassDB::bind_method(D_METHOD("set_angular_weight", "weight"), &SpatialDivergenceProfile::set_angular_weight);
    ClassDB::bind_method(D_METHOD("get_angular_weight"), &SpatialDivergenceProfile::get_angular_weight);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "angular_weight", PROPERTY_HINT_RANGE, "0.0,5.0,0.01"),
        "set_angular_weight",
        "get_angular_weight"
    );

    ClassDB::bind_method(D_METHOD("set_band_thresholds", "thresholds"), &SpatialDivergenceProfile::set_band_thresholds);
    ClassDB::bind_method(D_METHOD("get_band_thresholds"), &SpatialDivergenceProfile::get_band_thresholds);
    ADD_PROPERTY(
        PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "band_thresholds"),
        "set_band_thresholds",
        "get_band_thresholds"
    );

    ClassDB::bind_method(D_METHOD("set_band_names", "names"), &SpatialDivergenceProfile::set_band_names);
    ClassDB::bind_method(D_METHOD("get_band_names"), &SpatialDivergenceProfile::get_band_names);
    ADD_PROPERTY(
        PropertyInfo(Variant::PACKED_STRING_ARRAY, "band_names"),
        "set_band_names",
        "get_band_names"
    );

    ClassDB::bind_method(D_METHOD("set_response_curve", "curve"), &SpatialDivergenceProfile::set_response_curve);
    ClassDB::bind_method(D_METHOD("get_response_curve"), &SpatialDivergenceProfile::get_response_curve);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "response_curve", PROPERTY_HINT_RESOURCE_TYPE, "Curve"),
        "set_response_curve",
        "get_response_curve"
    );

    ClassDB::bind_method(D_METHOD("set_color_gradient", "gradient"), &SpatialDivergenceProfile::set_color_gradient);
    ClassDB::bind_method(D_METHOD("get_color_gradient"), &SpatialDivergenceProfile::get_color_gradient);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "color_gradient", PROPERTY_HINT_RESOURCE_TYPE, "Gradient"),
        "set_color_gradient",
        "get_color_gradient"
    );

    ClassDB::bind_method(D_METHOD("get_band_count"), &SpatialDivergenceProfile::get_band_count);
    ClassDB::bind_method(D_METHOD("get_band_name", "band_index"), &SpatialDivergenceProfile::get_band_name);
    ClassDB::bind_method(D_METHOD("sample_response", "normalized"), &SpatialDivergenceProfile::sample_response);
    ClassDB::bind_method(D_METHOD("sample_color", "normalized"), &SpatialDivergenceProfile::sample_color);
}

SpatialDivergenceProfile::SpatialDivergenceProfile() {
    band_thresholds_.push_back(0.03f);
    band_thresholds_.push_back(0.12f);
    band_thresholds_.push_back(0.25f);
    band_thresholds_.push_back(0.40f);
    band_thresholds_.push_back(0.55f);

    band_names_.push_back("Synced");
    band_names_.push_back("Subtle");
    band_names_.push_back("Notice");
    band_names_.push_back("Warning");
    band_names_.push_back("Critical");
    band_names_.push_back("OverLimit");

    _rebuild_sorted_thresholds();
}

void SpatialDivergenceProfile::_rebuild_sorted_thresholds() {
    const int64_t count = band_thresholds_.size();
    sorted_thresholds_.resize(static_cast<size_t>(count));
    for (int64_t i = 0; i < count; ++i) {
        sorted_thresholds_[static_cast<size_t>(i)] = std::max(0.0f, band_thresholds_[i]);
    }
    std::sort(sorted_thresholds_.begin(), sorted_thresholds_.end());
}

void SpatialDivergenceProfile::set_metric_mode(DivergenceMetricMode p_mode) {
    metric_mode_ = p_mode;
    emit_changed();
}

void SpatialDivergenceProfile::set_min_threshold(float p_threshold) {
    min_threshold_ = std::clamp(p_threshold, 0.0f, 10.0f);
    if (upper_limit_ < min_threshold_ + 0.01f) {
        upper_limit_ = min_threshold_ + 0.01f;
    }
    emit_changed();
}

void SpatialDivergenceProfile::set_upper_limit(float p_limit) {
    upper_limit_ = std::clamp(p_limit, std::max(0.01f, min_threshold_ + 0.01f), 20.0f);
    emit_changed();
}

void SpatialDivergenceProfile::set_upper_limit_dwell_sec(float p_seconds) {
    upper_limit_dwell_sec_ = std::clamp(p_seconds, 0.0f, 5.0f);
    emit_changed();
}

void SpatialDivergenceProfile::set_hysteresis_margin(float p_margin) {
    hysteresis_margin_ = std::clamp(p_margin, 0.0f, 1.0f);
    emit_changed();
}

void SpatialDivergenceProfile::set_angular_weight(float p_weight) {
    angular_weight_ = std::clamp(p_weight, 0.0f, 5.0f);
    emit_changed();
}

void SpatialDivergenceProfile::set_band_thresholds(const PackedFloat32Array &p_thresholds) {
    band_thresholds_ = p_thresholds;
    _rebuild_sorted_thresholds();
    emit_changed();
}

void SpatialDivergenceProfile::set_band_names(const PackedStringArray &p_names) {
    band_names_ = p_names;
    emit_changed();
}

void SpatialDivergenceProfile::set_response_curve(const Ref<Curve> &p_curve) {
    response_curve_ = p_curve;
    emit_changed();
}

void SpatialDivergenceProfile::set_color_gradient(const Ref<Gradient> &p_gradient) {
    color_gradient_ = p_gradient;
    emit_changed();
}

StringName SpatialDivergenceProfile::get_band_name(int32_t p_band_index) const {
    if (p_band_index >= 0 && p_band_index < band_names_.size()) {
        const String &label = band_names_[p_band_index];
        if (!label.is_empty()) {
            return StringName(label);
        }
    }
    return StringName(String("Band_") + String::num_int64(p_band_index));
}

float SpatialDivergenceProfile::sample_response(float p_normalized) const {
    const float t = std::clamp(p_normalized, 0.0f, 1.0f);
    if (response_curve_.is_valid()) {
        return std::clamp(response_curve_->sample_baked(t), 0.0f, 1.0f);
    }
    return t;
}

Color SpatialDivergenceProfile::sample_color(float p_normalized) const {
    const float t = std::clamp(p_normalized, 0.0f, 1.0f);
    if (color_gradient_.is_valid()) {
        return color_gradient_->sample(t);
    }
    return Color(1.0f, 1.0f, 1.0f, 1.0f);
}

} // namespace ideam::godot_ext
