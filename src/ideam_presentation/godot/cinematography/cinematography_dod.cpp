#include "godot/cinematography/cinematography_dod.h"

#include "core/cinematography/cinematography_ops.h"

#include <algorithm>

namespace ideam::godot_ext {

void CinematographyDOD::clear() noexcept {
    shadow_inputs_.clear();
    shadow_configs_.clear();
    shadow_prev_outputs_.clear();
    shadow_outputs_.clear();
    camera_rigs_.clear();
    active_frustum_ = core::CameraFrustumPOD{};
    telemetry_      = core::CinematographyTelemetryPOD{};
}

void CinematographyDOD::resize_shadows(size_t p_count) {
    shadow_inputs_.resize(p_count);
    shadow_configs_.resize(p_count);
    shadow_prev_outputs_.resize(p_count);
    shadow_outputs_.resize(p_count);
}

uint32_t CinematographyDOD::evaluate_shadows(float p_delta) {
    const size_t count = std::min({shadow_inputs_.size(), shadow_configs_.size(), shadow_outputs_.size()});
    if (count == 0u) {
        telemetry_.synced_shadow_nodes = 0u;
        return 0u;
    }
    const core::ShadowTransformOutputPOD *prev =
        (shadow_prev_outputs_.size() >= count) ? shadow_prev_outputs_.data() : nullptr;

    const uint32_t dirty = core::cinematography::evaluate_shadow_transforms_batch(
        shadow_inputs_.data(),
        shadow_configs_.data(),
        count,
        p_delta,
        prev,
        shadow_outputs_.data()
    );
    telemetry_.synced_shadow_nodes = dirty;
    return dirty;
}

bool CinematographyDOD::blend_camera_rigs(
    float p_time_sec,
    bool p_is_xr_active,
    core::CameraRigStatePOD &r_blended_out
) const noexcept {
    if (camera_rigs_.empty()) {
        return false;
    }
    return core::cinematography::blend_camera_rigs_batch(
        camera_rigs_.data(),
        camera_rigs_.size(),
        p_time_sec,
        p_is_xr_active,
        r_blended_out
    );
}

uint32_t CinematographyDOD::cull_points_frustum(
    const float *p_positions_xyz,
    size_t p_stride_floats,
    size_t p_count,
    float p_default_radius,
    bool p_use_w_as_radius,
    uint8_t *r_out_visible_mask
) const noexcept {
    return core::cinematography::evaluate_frustum_cull_batch(
        p_positions_xyz,
        p_stride_floats,
        p_count,
        active_frustum_,
        p_default_radius,
        p_use_w_as_radius,
        r_out_visible_mask
    );
}

} // namespace ideam::godot_ext
