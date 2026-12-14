#pragma once

/**
 * @file cinematography_dod.h
 * @brief Coarse `IDEAM_PRESENTATION_API` DOD coordinator bridging `DataOrientedCinematography`,
 *        `ShadowNode3D`, `LayeredCameraRig3D`, and `CameraRig3D` with pure-core `cinematography_ops`.
 *
 * @note Thread-safety: Mutating contiguous POD vectors and evaluating camera batches
 *       must occur on the Godot main thread.
 */

#include "export.h"
#include "core/cinematography/cinematography_common.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Non-`GDCLASS` DOD state coordinator driving batched shadow transforms,
 *        camera rig priority blending, frustum culling, and XR telemetry.
 */
class IDEAM_PRESENTATION_API CinematographyDOD {
private:
    std::vector<core::ShadowTransformInputPOD> shadow_inputs_;
    std::vector<core::ShadowTransformConfigPOD> shadow_configs_;
    std::vector<core::ShadowTransformOutputPOD> shadow_prev_outputs_;
    std::vector<core::ShadowTransformOutputPOD> shadow_outputs_;
    std::vector<core::CameraRigStatePOD> camera_rigs_;
    core::CameraFrustumPOD active_frustum_{};
    core::CinematographyTelemetryPOD telemetry_{};

public:
    CinematographyDOD() = default;
    ~CinematographyDOD() = default;

    CinematographyDOD(const CinematographyDOD &) = delete;
    CinematographyDOD &operator=(const CinematographyDOD &) = delete;

    /** @brief Clears all staged shadow, rig, frustum, and telemetry buffers. */
    void clear() noexcept;

    /** @brief Resizes staged shadow input/config/output arrays cleanly. */
    void resize_shadows(size_t p_count);

    /** @brief Direct mutable access to `ShadowTransformInputPOD` staging storage. */
    [[nodiscard]] std::vector<core::ShadowTransformInputPOD> &shadow_inputs() noexcept { return shadow_inputs_; }
    [[nodiscard]] const std::vector<core::ShadowTransformInputPOD> &shadow_inputs() const noexcept { return shadow_inputs_; }

    /** @brief Direct mutable access to `ShadowTransformConfigPOD` staging storage. */
    [[nodiscard]] std::vector<core::ShadowTransformConfigPOD> &shadow_configs() noexcept { return shadow_configs_; }
    [[nodiscard]] const std::vector<core::ShadowTransformConfigPOD> &shadow_configs() const noexcept { return shadow_configs_; }

    /** @brief Direct mutable access to previous frame `ShadowTransformOutputPOD` cache for damping. */
    [[nodiscard]] std::vector<core::ShadowTransformOutputPOD> &shadow_prev_outputs() noexcept { return shadow_prev_outputs_; }
    [[nodiscard]] const std::vector<core::ShadowTransformOutputPOD> &shadow_prev_outputs() const noexcept { return shadow_prev_outputs_; }

    /** @brief Direct access to evaluated `ShadowTransformOutputPOD` results. */
    [[nodiscard]] std::vector<core::ShadowTransformOutputPOD> &shadow_outputs() noexcept { return shadow_outputs_; }
    [[nodiscard]] const std::vector<core::ShadowTransformOutputPOD> &shadow_outputs() const noexcept { return shadow_outputs_; }

    /** @brief Direct mutable access to staged `CameraRigStatePOD` array. */
    [[nodiscard]] std::vector<core::CameraRigStatePOD> &camera_rigs() noexcept { return camera_rigs_; }
    [[nodiscard]] const std::vector<core::CameraRigStatePOD> &camera_rigs() const noexcept { return camera_rigs_; }

    /** @brief Evaluates all staged shadow transforms for `p_delta` seconds and returns dirty count. */
    uint32_t evaluate_shadows(float p_delta);

    /** @brief Priority-blends `camera_rigs_` into `r_blended_out` with optional XR comfort gating. */
    bool blend_camera_rigs(
        float p_time_sec,
        bool p_is_xr_active,
        core::CameraRigStatePOD &r_blended_out
    ) const noexcept;

    /** @brief Updates the active `CameraFrustumPOD` snapshot for DOD queries and telemetry. */
    void set_active_frustum(const core::CameraFrustumPOD &p_frustum) noexcept { active_frustum_ = p_frustum; }
    [[nodiscard]] const core::CameraFrustumPOD &get_active_frustum() const noexcept { return active_frustum_; }

    /** @brief Runs batch frustum intersection against `active_frustum_`. */
    uint32_t cull_points_frustum(
        const float *p_positions_xyz,
        size_t p_stride_floats,
        size_t p_count,
        float p_default_radius,
        bool p_use_w_as_radius,
        uint8_t *r_out_visible_mask
    ) const noexcept;

    /** @brief Mutable access to aggregated `CinematographyTelemetryPOD`. */
    [[nodiscard]] core::CinematographyTelemetryPOD &telemetry_mut() noexcept { return telemetry_; }
    /** @brief Read-only access to aggregated `CinematographyTelemetryPOD`. */
    [[nodiscard]] const core::CinematographyTelemetryPOD &get_telemetry() const noexcept { return telemetry_; }
};

} // namespace ideam::godot_ext
