#pragma once

/**
 * @file spatial_divergence_profile.h
 * @brief Reusable Godot `Resource` defining spatial/XR divergence thresholds, hysteresis, and response curves.
 *
 * Allows games and XR experiences to share one `.tres` configuration across multiple
 * `SpatialDivergenceMonitor3D` instances (e.g., left/right ghost hands, head tether, or grip breakaway)
 * while keeping visual presentation (`response_curve`, `color_gradient`) decoupled and user-defined.
 *
 * @note Thread-safety: Godot `Resource`; mutate on the Godot main thread.
 */

#include "export.h"
#include "core/vr/spatial_divergence_math.h"

#include <godot_cpp/classes/curve.hpp>
#include <godot_cpp/classes/gradient.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Divergence measurement metric exposed to Godot for `SpatialDivergenceProfile`.
 */
enum DivergenceMetricMode : int32_t {
    DIVERGENCE_METRIC_LINEAR_DISTANCE   = 0, ///< Euclidean translation offset in meters.
    DIVERGENCE_METRIC_ANGULAR_RADIANS   = 1, ///< Shortest-arc quaternion rotation error in radians.
    DIVERGENCE_METRIC_COMBINED_WEIGHTED = 2  ///< Linear meters + `angular_weight * angular_radians`.
};

/**
 * @brief Configurable threshold, hysteresis, curve, and gradient asset for `SpatialDivergenceMonitor3D`.
 */
class IDEAM_FOUNDATION_API SpatialDivergenceProfile : public godot::Resource {
    GDCLASS(SpatialDivergenceProfile, godot::Resource)

private:
    DivergenceMetricMode metric_mode_ = DIVERGENCE_METRIC_LINEAR_DISTANCE;
    float min_threshold_ = 0.03f;
    float upper_limit_ = 0.55f;
    float upper_limit_dwell_sec_ = 0.12f;
    float hysteresis_margin_ = 0.01f;
    float angular_weight_ = 0.25f;

    godot::PackedFloat32Array band_thresholds_;
    godot::PackedStringArray band_names_;
    godot::Ref<godot::Curve> response_curve_;
    godot::Ref<godot::Gradient> color_gradient_;

    std::vector<float> sorted_thresholds_;

    void _rebuild_sorted_thresholds();

protected:
    static void _bind_methods();

public:
    SpatialDivergenceProfile();
    ~SpatialDivergenceProfile() override = default;

    /** @brief Sets the divergence metric mode (`Linear Distance`, `Angular Radians`, `Combined Weighted`). */
    void set_metric_mode(DivergenceMetricMode p_mode);
    /** @brief Returns the active `DivergenceMetricMode`. */
    [[nodiscard]] DivergenceMetricMode get_metric_mode() const noexcept { return metric_mode_; }

    /** @brief Sets the lower metric bound mapped to normalized `0.0` (`[0.0, 10.0]`, clamped). */
    void set_min_threshold(float p_threshold);
    /** @brief Returns the lower normalization bound. */
    [[nodiscard]] float get_min_threshold() const noexcept { return min_threshold_; }

    /** @brief Sets the upper metric limit mapped to normalized `1.0` and limit-latch detection (`>= 0.01`). */
    void set_upper_limit(float p_limit);
    /** @brief Returns the upper divergence limit. */
    [[nodiscard]] float get_upper_limit() const noexcept { return upper_limit_; }

    /** @brief Sets continuous dwell seconds at or above `upper_limit` before latching exceeded (`[0.0, 5.0]`). */
    void set_upper_limit_dwell_sec(float p_seconds);
    /** @brief Returns the upper-limit dwell duration in seconds. */
    [[nodiscard]] float get_upper_limit_dwell_sec() const noexcept { return upper_limit_dwell_sec_; }

    /** @brief Sets downward hysteresis deadband subtracted from thresholds on de-escalation (`[0.0, 1.0]`). */
    void set_hysteresis_margin(float p_margin);
    /** @brief Returns the downward hysteresis deadband. */
    [[nodiscard]] float get_hysteresis_margin() const noexcept { return hysteresis_margin_; }

    /** @brief Sets angular weight multiplier used in `DIVERGENCE_METRIC_COMBINED_WEIGHTED` mode (`[0.0, 5.0]`). */
    void set_angular_weight(float p_weight);
    /** @brief Returns the angular weight multiplier. */
    [[nodiscard]] float get_angular_weight() const noexcept { return angular_weight_; }

    /** @brief Assigns boundary thresholds partitioning `[0, +inf)` into `N + 1` monotonic bands. */
    void set_band_thresholds(const godot::PackedFloat32Array &p_thresholds);
    /** @brief Returns the configured threshold array. */
    [[nodiscard]] godot::PackedFloat32Array get_band_thresholds() const { return band_thresholds_; }

    /** @brief Assigns optional human-readable names for bands `0..N`. */
    void set_band_names(const godot::PackedStringArray &p_names);
    /** @brief Returns the configured band names array. */
    [[nodiscard]] godot::PackedStringArray get_band_names() const { return band_names_; }

    /** @brief Assigns an optional `Curve` remapping normalized `[0..1]` divergence before shader/signal output. */
    void set_response_curve(const godot::Ref<godot::Curve> &p_curve);
    /** @brief Returns the optional `Curve` response remapper. */
    [[nodiscard]] godot::Ref<godot::Curve> get_response_curve() const { return response_curve_; }

    /** @brief Assigns an optional `Gradient` sampled by `sample_color()` and `SpatialDivergenceMonitor3D` shader color output. */
    void set_color_gradient(const godot::Ref<godot::Gradient> &p_gradient);
    /** @brief Returns the optional `Gradient`. */
    [[nodiscard]] godot::Ref<godot::Gradient> get_color_gradient() const { return color_gradient_; }

    /** @brief Returns the total number of bands (`sorted_thresholds.size() + 1`). */
    [[nodiscard]] int32_t get_band_count() const noexcept {
        return static_cast<int32_t>(sorted_thresholds_.size()) + 1;
    }

    /** @brief Returns the label for `p_band_index`, or `"Band_<index>"` if unnamed. */
    [[nodiscard]] godot::StringName get_band_name(int32_t p_band_index) const;

    /** @brief Evaluates `response_curve` at clamped `p_normalized`, or returns `p_normalized` if unset. */
    [[nodiscard]] float sample_response(float p_normalized) const;

    /** @brief Samples `color_gradient` at clamped `p_normalized`, or returns opaque white if unset. */
    [[nodiscard]] godot::Color sample_color(float p_normalized) const;

    /** @brief Zero-allocation contiguous span of ascending thresholds for DOD step evaluation. */
    [[nodiscard]] std::span<const float> get_sorted_thresholds_span() const noexcept {
        return sorted_thresholds_;
    }

    /** @brief Populates a `core::SpatialDivergenceConfigView` pointing into this profile's sorted thresholds. */
    [[nodiscard]] core::SpatialDivergenceConfigView to_config_view(float p_smoothing_hz) const noexcept {
        core::SpatialDivergenceConfigView view{};
        view.min_threshold = min_threshold_;
        view.upper_limit = upper_limit_;
        view.upper_limit_dwell_sec = upper_limit_dwell_sec_;
        view.hysteresis_margin = hysteresis_margin_;
        view.angular_weight = angular_weight_;
        view.smoothing_hz = p_smoothing_hz;
        view.metric_mode = static_cast<core::SpatialDivergenceMetric>(metric_mode_);
        view.sorted_thresholds = sorted_thresholds_;
        return view;
    }
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::DivergenceMetricMode);
