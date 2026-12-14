#pragma once

/**
 * @file cinematography_ops.h
 * @brief Coarse `IDEAM_PRESENTATION_API` pure C++26 DOD batch kernels for `IdeamCinematography`.
 *
 * Compiled under `pure_core_env` with zero `godot_cpp` dependencies.
 *
 * @note Thread-safety: Stateless batch functions operating solely on caller-owned POD arrays.
 */

#include "export.h"
#include "core/cinematography/cinematography_common.h"

#include <cstddef>
#include <cstdint>

namespace ideam::core::cinematography {

/**
 * @brief Evaluates one shadow transform from `p_in` and `p_cfg`, supporting coordinate anchors,
 *        180-degree portal inversion, multiplicative scalars, additive offsets, exponential damping,
 *        and XR IPD eye-separation scaling.
 */
IDEAM_PRESENTATION_API void evaluate_shadow_transform_single(
    const ShadowTransformInputPOD &p_in,
    const ShadowTransformConfigPOD &p_cfg,
    float p_delta,
    const ShadowTransformOutputPOD *p_prev_opt,
    ShadowTransformOutputPOD &r_out
) noexcept;

/**
 * @brief Batch-evaluates `p_count` shadow transforms into `r_outputs` and returns dirty count.
 */
IDEAM_PRESENTATION_API uint32_t evaluate_shadow_transforms_batch(
    const ShadowTransformInputPOD *p_inputs,
    const ShadowTransformConfigPOD *p_configs,
    size_t p_count,
    float p_delta,
    const ShadowTransformOutputPOD *p_prev_opt,
    ShadowTransformOutputPOD *r_outputs
) noexcept;

/**
 * @brief Extracts asymmetric frustum bounds and Godot `Camera3D::set_frustum` parameters
 *        from a column-major 4x4 projection matrix (such as `XRInterface::get_projection_for_view`).
 */
IDEAM_PRESENTATION_API bool extract_asymmetric_frustum_from_projection(
    const double p_proj16[16],
    float p_near,
    float p_far,
    AsymmetricFrustumParamsPOD &r_out
) noexcept;

/**
 * @brief Computes Eric Lengyel's oblique near-plane clip projection matrix (column-major 4x4)
 *        for portal surface rendering without depth artifacts behind the exit portal.
 */
IDEAM_PRESENTATION_API void compute_oblique_clip_matrix(
    const float p_proj16[16],
    const float p_clip_plane_cam[4],
    float r_out_proj16[16]
) noexcept;

/**
 * @brief Priority-sorts and blends active virtual `CameraRigStatePOD`s, applying deterministic
 *        shake and `XRComfortMode` constraints when XR is active.
 */
IDEAM_PRESENTATION_API bool blend_camera_rigs_batch(
    const CameraRigStatePOD *p_rigs,
    size_t p_count,
    float p_time_sec,
    bool p_is_xr_active,
    CameraRigStatePOD &r_blended_out
) noexcept;

/**
 * @brief Evaluates frustum intersection across packed `xyz` or `xyzw` point/sphere positions.
 */
IDEAM_PRESENTATION_API uint32_t evaluate_frustum_cull_batch(
    const float *p_positions_xyz,
    size_t p_stride_floats,
    size_t p_count,
    const CameraFrustumPOD &p_frustum,
    float p_default_radius,
    bool p_use_w_as_radius,
    uint8_t *r_out_visible_mask
) noexcept;

/**
 * @brief Evaluates directional dot-product or 3D collinear line alignment tests across packed positions.
 */
IDEAM_PRESENTATION_API uint32_t evaluate_directional_alignment_batch(
    const float *p_values,
    size_t p_components,
    size_t p_stride_floats,
    size_t p_count,
    DirectionalComparison p_op,
    const float p_target_dir[4],
    const float p_line_start[4],
    const float p_line_end[4],
    float p_angle_cos_threshold,
    float p_alignment_tolerance,
    uint8_t *r_out_mask
) noexcept;

} // namespace ideam::core::cinematography
