#pragma once

/**
 * @file spatial_divergence_math.h
 * @brief Pure C++26 DOD math and hysteresis state machine for spatial/XR pose divergence monitoring.
 *
 * Evaluates linear, angular, or weighted combined divergence between a reference pose and a
 * tracked pose with zero heap allocations, optional exponential smoothing, ordered monotonic
 * hysteresis bands, and upper-limit dwell timing.
 *
 * @note Layer isolation: Pure C++26 STL with ZERO `godot_cpp` includes.
 * @note Thread-safety: `SpatialDivergenceStatePOD` and `SpatialDivergenceStepResult` are
 *       trivially copyable PODs; `evaluate_divergence_step()` is reentrant across independent states.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <type_traits>

namespace ideam::core {

/**
 * @brief Divergence metric computed between reference and tracked transforms.
 */
enum class SpatialDivergenceMetric : int32_t {
    LinearDistance   = 0, ///< Euclidean translation offset in meters.
    AngularRadians   = 1, ///< Shortest-arc quaternion rotation error in radians.
    CombinedWeighted = 2  ///< Linear meters + `angular_weight * angular_radians`.
};

/**
 * @brief Cache-line aligned POD storing continuous and discrete spatial divergence state.
 */
struct alignas(64) SpatialDivergenceStatePOD {
    float linear_distance = 0.0f;       ///< Raw Euclidean distance in meters.
    float angular_radians = 0.0f;       ///< Raw shortest-arc orientation difference in radians.
    float metric_value = 0.0f;          ///< Selected (and optionally smoothed) metric value.
    float normalized = 0.0f;            ///< Linearly normalized `[0..1]` progress between `min_threshold` and `upper_limit`.
    float shaped_normalized = 0.0f;     ///< Response-shaped `[0..1]` value (defaults to `normalized`).
    float delta_x = 0.0f;               ///< World-space X offset (`tracked - reference`).
    float delta_y = 0.0f;               ///< World-space Y offset (`tracked - reference`).
    float delta_z = 0.0f;               ///< World-space Z offset (`tracked - reference`).
    float upper_limit_dwell_sec = 0.0f; ///< Accumulated seconds continuously at or above `upper_limit`.
    int32_t current_band = 0;           ///< Active monotonic hysteresis band (`0` .. `thresholds.size()`).
    uint8_t upper_limit_active = 0u;    ///< Non-zero while latched past `upper_limit` after dwell elapsed.
    uint8_t tolerance_exited = 0u;      ///< Non-zero while `current_band > 0`.
    uint8_t initialized = 0u;           ///< Non-zero after the initial baseline tick.
    uint8_t pad0_ = 0u;                 ///< Alignment padding.
    uint8_t reserved_[20] = {};         ///< Reserved padding to 64 bytes.
};

static_assert(std::is_trivially_copyable_v<SpatialDivergenceStatePOD>, "SpatialDivergenceStatePOD must be trivially copyable.");
static_assert(sizeof(SpatialDivergenceStatePOD) == 64, "SpatialDivergenceStatePOD must remain 64 bytes.");
static_assert(alignof(SpatialDivergenceStatePOD) == 64, "SpatialDivergenceStatePOD must be 64-byte aligned.");

/**
 * @brief 16-byte aligned transition summary emitted by `evaluate_divergence_step()`.
 */
struct alignas(16) SpatialDivergenceStepResult {
    int32_t prev_band = 0;              ///< Band index prior to this step.
    int32_t new_band = 0;               ///< Band index after this step.
    uint8_t entered_tolerance = 0u;     ///< Non-zero when transitioning from band `> 0` into band `0`.
    uint8_t exited_tolerance = 0u;      ///< Non-zero when transitioning from band `0` into band `> 0`.
    uint8_t exceeded_upper_limit = 0u;  ///< Non-zero on the frame upper-limit dwell latches active.
    uint8_t recovered_upper_limit = 0u; ///< Non-zero on the frame upper-limit hysteresis clears.
    uint8_t reserved_[4] = {};          ///< Explicit padding to 16 bytes.
};

static_assert(std::is_trivially_copyable_v<SpatialDivergenceStepResult>, "SpatialDivergenceStepResult must be trivially copyable.");
static_assert(sizeof(SpatialDivergenceStepResult) == 16, "SpatialDivergenceStepResult must remain 16 bytes.");
static_assert(alignof(SpatialDivergenceStepResult) == 16, "SpatialDivergenceStepResult must be 16-byte aligned.");

/**
 * @brief Non-owning evaluation parameters passed into `evaluate_divergence_step()`.
 */
struct SpatialDivergenceConfigView {
    float min_threshold = 0.03f;         ///< Lower bound mapped to `normalized = 0.0`.
    float upper_limit = 0.55f;           ///< Upper bound mapped to `normalized = 1.0` and limit latch.
    float upper_limit_dwell_sec = 0.12f; ///< Seconds continuously `>= upper_limit` before latching.
    float hysteresis_margin = 0.01f;     ///< Downward deadband subtracting from thresholds on de-escalation.
    float angular_weight = 0.25f;        ///< Weight applied to `angular_radians` in `CombinedWeighted` mode.
    float smoothing_hz = 0.0f;           ///< Exponential low-pass cutoff (`<= 0` disables smoothing).
    SpatialDivergenceMetric metric_mode = SpatialDivergenceMetric::LinearDistance;
    std::span<const float> sorted_thresholds; ///< Ascending threshold sequence partitioning bands `[0..N]`.
};

/**
 * @brief Advances `r_state` for one frame/sample and returns discrete band and upper-limit transitions.
 * @param r_state Persistent per-monitor state POD mutated in place.
 * @param p_cfg Non-owning configuration view with sorted ascending thresholds.
 * @param p_dx World X offset (`tracked - reference`).
 * @param p_dy World Y offset (`tracked - reference`).
 * @param p_dz World Z offset (`tracked - reference`).
 * @param p_angular_radians Shortest-arc rotation error in radians (`>= 0`).
 * @param p_delta_sec Frame delta time in seconds (`>= 0`).
 * @return Discrete band and upper-limit transition flags for this step.
 */
[[nodiscard]] inline SpatialDivergenceStepResult evaluate_divergence_step(
    SpatialDivergenceStatePOD &r_state,
    const SpatialDivergenceConfigView &p_cfg,
    float p_dx,
    float p_dy,
    float p_dz,
    float p_angular_radians,
    float p_delta_sec
) noexcept {
    SpatialDivergenceStepResult result{};

    const float dist = std::sqrt(p_dx * p_dx + p_dy * p_dy + p_dz * p_dz);
    const float ang = std::max(0.0f, p_angular_radians);

    r_state.delta_x = p_dx;
    r_state.delta_y = p_dy;
    r_state.delta_z = p_dz;
    r_state.linear_distance = dist;
    r_state.angular_radians = ang;

    float raw_metric = dist;
    if (p_cfg.metric_mode == SpatialDivergenceMetric::AngularRadians) {
        raw_metric = ang;
    } else if (p_cfg.metric_mode == SpatialDivergenceMetric::CombinedWeighted) {
        raw_metric = dist + std::max(0.0f, p_cfg.angular_weight) * ang;
    }

    if (r_state.initialized != 0u && p_cfg.smoothing_hz > 0.0f && p_delta_sec > 0.0f) {
        const float alpha = 1.0f - std::exp(-p_cfg.smoothing_hz * p_delta_sec);
        r_state.metric_value = r_state.metric_value + (raw_metric - r_state.metric_value) * alpha;
    } else {
        r_state.metric_value = raw_metric;
    }

    const float span = std::max(1e-5f, p_cfg.upper_limit - p_cfg.min_threshold);
    r_state.normalized = std::clamp((r_state.metric_value - p_cfg.min_threshold) / span, 0.0f, 1.0f);
    r_state.shaped_normalized = r_state.normalized;

    const int32_t threshold_count = static_cast<int32_t>(p_cfg.sorted_thresholds.size());
    const float hyst = std::max(0.0f, p_cfg.hysteresis_margin);

    if (r_state.initialized == 0u) {
        int32_t initial_band = 0;
        while (initial_band < threshold_count &&
               r_state.metric_value >= p_cfg.sorted_thresholds[static_cast<size_t>(initial_band)]) {
            ++initial_band;
        }
        r_state.current_band = initial_band;
        r_state.tolerance_exited = (initial_band > 0) ? 1u : 0u;
        r_state.upper_limit_active = 0u;
        r_state.upper_limit_dwell_sec = 0.0f;
        r_state.initialized = 1u;

        result.prev_band = initial_band;
        result.new_band = initial_band;
        return result;
    }

    const int32_t prev_band = std::clamp(r_state.current_band, 0, threshold_count);
    int32_t next_band = prev_band;

    while (next_band < threshold_count &&
           r_state.metric_value >= p_cfg.sorted_thresholds[static_cast<size_t>(next_band)]) {
        ++next_band;
    }
    while (next_band > 0 &&
           r_state.metric_value <= std::max(0.0f, p_cfg.sorted_thresholds[static_cast<size_t>(next_band - 1)] - hyst)) {
        --next_band;
    }

    r_state.current_band = next_band;
    r_state.tolerance_exited = (next_band > 0) ? 1u : 0u;

    result.prev_band = prev_band;
    result.new_band = next_band;
    result.exited_tolerance = (prev_band == 0 && next_band > 0) ? 1u : 0u;
    result.entered_tolerance = (prev_band > 0 && next_band == 0) ? 1u : 0u;

    const float upper = std::max(0.0f, p_cfg.upper_limit);
    if (r_state.upper_limit_active == 0u) {
        if (r_state.metric_value >= upper) {
            r_state.upper_limit_dwell_sec += std::max(0.0f, p_delta_sec);
            if (r_state.upper_limit_dwell_sec >= std::max(0.0f, p_cfg.upper_limit_dwell_sec)) {
                r_state.upper_limit_active = 1u;
                result.exceeded_upper_limit = 1u;
            }
        } else {
            r_state.upper_limit_dwell_sec = 0.0f;
        }
    } else {
        if (r_state.metric_value <= std::max(0.0f, upper - hyst)) {
            r_state.upper_limit_active = 0u;
            r_state.upper_limit_dwell_sec = 0.0f;
            result.recovered_upper_limit = 1u;
        }
    }

    return result;
}

} // namespace ideam::core
