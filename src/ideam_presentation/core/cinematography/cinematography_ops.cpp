#include "core/cinematography/cinematography_ops.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ideam::core::cinematography {

namespace {

inline void apply_scalar_and_offset(
    const float p_val[3],
    const float p_scalar[3],
    const float p_offset[3],
    ShadowApplyOrder p_order,
    float r_out[3]
) noexcept {
    if (p_order == ShadowApplyOrder::OFFSET_THEN_SCALE) {
        r_out[0] = (p_val[0] + p_offset[0]) * p_scalar[0];
        r_out[1] = (p_val[1] + p_offset[1]) * p_scalar[1];
        r_out[2] = (p_val[2] + p_offset[2]) * p_scalar[2];
    } else {
        r_out[0] = p_val[0] * p_scalar[0] + p_offset[0];
        r_out[1] = p_val[1] * p_scalar[1] + p_offset[1];
        r_out[2] = p_val[2] * p_scalar[2] + p_offset[2];
    }
}

inline void safe_div3(const float a[3], const float b[3], float r_out[3]) noexcept {
    for (int i = 0; i < 3; ++i) {
        r_out[i] = (std::abs(b[i]) > 1e-6f) ? (a[i] / b[i]) : a[i];
    }
}

} // namespace

void evaluate_shadow_transform_single(
    const ShadowTransformInputPOD &p_in,
    const ShadowTransformConfigPOD &p_cfg,
    float p_delta,
    const ShadowTransformOutputPOD *p_prev_opt,
    ShadowTransformOutputPOD &r_out
) noexcept {
    r_out.owner_slot = p_in.owner_slot;
    r_out.eye_index  = p_in.eye_index;
    r_out.flags      = p_in.flags;

    if ((p_cfg.sync_flags & shadow_sync_flags::ENABLED) == 0u ||
        (p_in.flags & shadow_sync_flags::ENABLED) == 0u) {
        r_out.position[0] = p_in.position[0];
        r_out.position[1] = p_in.position[1];
        r_out.position[2] = p_in.position[2];
        for (int i = 0; i < 4; ++i) r_out.rotation_xyzw[i] = p_in.rotation_xyzw[i];
        for (int i = 0; i < 3; ++i) r_out.scale[i] = p_in.scale[i];
        r_out.dirty         = 0u;
        r_out.delta_applied = 0.0f;
        return;
    }

    const auto space_mode  = static_cast<ShadowSpaceMode>(p_cfg.space_mode);
    const auto apply_order = static_cast<ShadowApplyOrder>(p_cfg.apply_order);
    const auto ipd_mode    = static_cast<XRIPDScaleMode>(p_cfg.ipd_scale_mode);

    float src_pos[3]  = {p_in.position[0], p_in.position[1], p_in.position[2]};
    float head_pos[3] = {p_in.head_center_pos[0], p_in.head_center_pos[1], p_in.head_center_pos[2]};
    float src_rot[4]  = {p_in.rotation_xyzw[0], p_in.rotation_xyzw[1], p_in.rotation_xyzw[2], p_in.rotation_xyzw[3]};
    float src_scl[3]  = {p_in.scale[0], p_in.scale[1], p_in.scale[2]};
    quat_normalize(src_rot);

    // If tracking a stereo eye with head_center provided and IPD mode != MATCH_POSITION_SCALAR,
    // transform the head center cleanly and re-apply the eye IPD offset afterward.
    const bool separate_ipd =
        (p_in.has_head_center != 0u) &&
        (ipd_mode != XRIPDScaleMode::MATCH_POSITION_SCALAR);

    float eye_offset_world[3] = {0.0f, 0.0f, 0.0f};
    if (separate_ipd) {
        eye_offset_world[0] = src_pos[0] - head_pos[0];
        eye_offset_world[1] = src_pos[1] - head_pos[1];
        eye_offset_world[2] = src_pos[2] - head_pos[2];
        src_pos[0] = head_pos[0];
        src_pos[1] = head_pos[1];
        src_pos[2] = head_pos[2];
    }

    float eval_pos[3] = {src_pos[0], src_pos[1], src_pos[2]};
    float eval_rot[4] = {src_rot[0], src_rot[1], src_rot[2], src_rot[3]};
    float eval_scl[3] = {src_scl[0], src_scl[1], src_scl[2]};

    const bool use_anchors =
        (space_mode == ShadowSpaceMode::ANCHOR_RELATIVE ||
         space_mode == ShadowSpaceMode::PORTAL_RELATIVE);

    if (use_anchors) {
        float src_anc_q[4] = {
            p_cfg.source_anchor_quat[0], p_cfg.source_anchor_quat[1],
            p_cfg.source_anchor_quat[2], p_cfg.source_anchor_quat[3]
        };
        float dst_anc_q[4] = {
            p_cfg.target_anchor_quat[0], p_cfg.target_anchor_quat[1],
            p_cfg.target_anchor_quat[2], p_cfg.target_anchor_quat[3]
        };
        quat_normalize(src_anc_q);
        quat_normalize(dst_anc_q);

        float inv_src_q[4];
        quat_conj(src_anc_q, inv_src_q);

        // 1. Source -> source_anchor local space
        const float rel_p[3] = {
            src_pos[0] - p_cfg.source_anchor_pos[0],
            src_pos[1] - p_cfg.source_anchor_pos[1],
            src_pos[2] - p_cfg.source_anchor_pos[2]
        };
        float local_pos[3];
        quat_rotate_vec3(inv_src_q, rel_p, local_pos);
        safe_div3(local_pos, p_cfg.source_anchor_scale, local_pos);

        float local_rot[4];
        quat_mul(inv_src_q, src_rot, local_rot);
        quat_normalize(local_rot);

        float local_scl[3];
        safe_div3(src_scl, p_cfg.source_anchor_scale, local_scl);

        // 2. Optional 180-deg Y portal flip
        const bool do_flip =
            (space_mode == ShadowSpaceMode::PORTAL_RELATIVE) ||
            ((p_cfg.sync_flags & shadow_sync_flags::PORTAL_FLIP_180) != 0u);
        if (do_flip) {
            local_pos[0] = -local_pos[0];
            local_pos[2] = -local_pos[2];
            constexpr float kPortalFlipY[4] = {0.0f, 1.0f, 0.0f, 0.0f};
            float flipped_rot[4];
            quat_mul(kPortalFlipY, local_rot, flipped_rot);
            for (int i = 0; i < 4; ++i) local_rot[i] = flipped_rot[i];
            quat_normalize(local_rot);
        }

        // 3. Apply multiplicative scalars + additive offsets in local anchor space
        float mod_pos[3];
        apply_scalar_and_offset(local_pos, p_cfg.position_scalar, p_cfg.position_offset, apply_order, mod_pos);

        float pitch = 0.0f, yaw = 0.0f, roll = 0.0f;
        euler_yxz_from_quat(local_rot, pitch, yaw, roll);
        const float euler_in[3] = {pitch, yaw, roll};
        float euler_out[3];
        apply_scalar_and_offset(euler_in, p_cfg.rotation_scalar, p_cfg.rotation_offset_rad, apply_order, euler_out);
        float mod_rot[4];
        quat_from_euler_yxz(euler_out[0], euler_out[1], euler_out[2], mod_rot);

        float mod_scl[3];
        apply_scalar_and_offset(local_scl, p_cfg.scale_scalar, p_cfg.scale_offset, apply_order, mod_scl);

        // 4. Local target_anchor space -> world space
        const float scaled_p[3] = {
            mod_pos[0] * p_cfg.target_anchor_scale[0],
            mod_pos[1] * p_cfg.target_anchor_scale[1],
            mod_pos[2] * p_cfg.target_anchor_scale[2]
        };
        float rotated_p[3];
        quat_rotate_vec3(dst_anc_q, scaled_p, rotated_p);
        eval_pos[0] = p_cfg.target_anchor_pos[0] + rotated_p[0];
        eval_pos[1] = p_cfg.target_anchor_pos[1] + rotated_p[1];
        eval_pos[2] = p_cfg.target_anchor_pos[2] + rotated_p[2];

        quat_mul(dst_anc_q, mod_rot, eval_rot);
        quat_normalize(eval_rot);

        eval_scl[0] = mod_scl[0] * p_cfg.target_anchor_scale[0];
        eval_scl[1] = mod_scl[1] * p_cfg.target_anchor_scale[1];
        eval_scl[2] = mod_scl[2] * p_cfg.target_anchor_scale[2];

        if (separate_ipd) {
            float local_eye[3];
            quat_rotate_vec3(inv_src_q, eye_offset_world, local_eye);
            if (do_flip) {
                local_eye[0] = -local_eye[0];
                local_eye[2] = -local_eye[2];
            }
            const float ipd_scale = (ipd_mode == XRIPDScaleMode::CUSTOM_IPD_SCALE) ? p_cfg.custom_ipd_scale : 1.0f;
            float rotated_eye[3];
            quat_rotate_vec3(dst_anc_q, local_eye, rotated_eye);
            eval_pos[0] += rotated_eye[0] * ipd_scale;
            eval_pos[1] += rotated_eye[1] * ipd_scale;
            eval_pos[2] += rotated_eye[2] * ipd_scale;
        }
    } else {
        // GLOBAL or LOCAL space
        apply_scalar_and_offset(src_pos, p_cfg.position_scalar, p_cfg.position_offset, apply_order, eval_pos);

        float pitch = 0.0f, yaw = 0.0f, roll = 0.0f;
        euler_yxz_from_quat(src_rot, pitch, yaw, roll);
        const float euler_in[3] = {pitch, yaw, roll};
        float euler_out[3];
        apply_scalar_and_offset(euler_in, p_cfg.rotation_scalar, p_cfg.rotation_offset_rad, apply_order, euler_out);
        quat_from_euler_yxz(euler_out[0], euler_out[1], euler_out[2], eval_rot);

        apply_scalar_and_offset(src_scl, p_cfg.scale_scalar, p_cfg.scale_offset, apply_order, eval_scl);

        if (separate_ipd) {
            const float ipd_scale = (ipd_mode == XRIPDScaleMode::CUSTOM_IPD_SCALE) ? p_cfg.custom_ipd_scale : 1.0f;
            eval_pos[0] += eye_offset_world[0] * ipd_scale;
            eval_pos[1] += eye_offset_world[1] * ipd_scale;
            eval_pos[2] += eye_offset_world[2] * ipd_scale;
        }
    }

    // Component mask gating
    if ((p_cfg.sync_flags & shadow_sync_flags::POSITION) == 0u) {
        eval_pos[0] = p_in.position[0];
        eval_pos[1] = p_in.position[1];
        eval_pos[2] = p_in.position[2];
    }
    if ((p_cfg.sync_flags & shadow_sync_flags::ROTATION) == 0u) {
        for (int i = 0; i < 4; ++i) eval_rot[i] = p_in.rotation_xyzw[i];
    }
    if ((p_cfg.sync_flags & shadow_sync_flags::SCALE) == 0u) {
        eval_scl[0] = p_in.scale[0];
        eval_scl[1] = p_in.scale[1];
        eval_scl[2] = p_in.scale[2];
    }

    // Optional exponential damping against previous output
    float delta_mag = 0.0f;
    if (p_prev_opt && p_cfg.damping_speed > 0.0f && p_delta > 0.0f) {
        const float alpha = 1.0f - std::exp(-p_cfg.damping_speed * p_delta);
        for (int i = 0; i < 3; ++i) {
            eval_pos[i] = p_prev_opt->position[i] + (eval_pos[i] - p_prev_opt->position[i]) * alpha;
            eval_scl[i] = p_prev_opt->scale[i] + (eval_scl[i] - p_prev_opt->scale[i]) * alpha;
        }
        float damped_rot[4];
        quat_nlerp_shortest(p_prev_opt->rotation_xyzw, eval_rot, alpha, damped_rot);
        for (int i = 0; i < 4; ++i) eval_rot[i] = damped_rot[i];
    }

    if (p_prev_opt) {
        for (int i = 0; i < 3; ++i) {
            delta_mag += std::abs(eval_pos[i] - p_prev_opt->position[i]);
            delta_mag += std::abs(eval_scl[i] - p_prev_opt->scale[i]);
        }
        for (int i = 0; i < 4; ++i) {
            delta_mag += std::abs(eval_rot[i] - p_prev_opt->rotation_xyzw[i]);
        }
        r_out.dirty = (delta_mag > 1e-6f) ? 1u : 0u;
    } else {
        r_out.dirty = 1u;
    }

    for (int i = 0; i < 3; ++i) {
        r_out.position[i] = eval_pos[i];
        r_out.scale[i]    = eval_scl[i];
    }
    for (int i = 0; i < 4; ++i) {
        r_out.rotation_xyzw[i] = eval_rot[i];
    }
    r_out.delta_applied = delta_mag;
}

uint32_t evaluate_shadow_transforms_batch(
    const ShadowTransformInputPOD *p_inputs,
    const ShadowTransformConfigPOD *p_configs,
    size_t p_count,
    float p_delta,
    const ShadowTransformOutputPOD *p_prev_opt,
    ShadowTransformOutputPOD *r_outputs
) noexcept {
    if (!p_inputs || !p_configs || !r_outputs || p_count == 0u) {
        return 0u;
    }
    uint32_t dirty_count = 0u;
    for (size_t i = 0u; i < p_count; ++i) {
        const ShadowTransformOutputPOD *prev = p_prev_opt ? &p_prev_opt[i] : nullptr;
        evaluate_shadow_transform_single(p_inputs[i], p_configs[i], p_delta, prev, r_outputs[i]);
        if (r_outputs[i].dirty != 0u) {
            ++dirty_count;
        }
    }
    return dirty_count;
}

bool extract_asymmetric_frustum_from_projection(
    const double p_proj16[16],
    float p_near,
    float p_far,
    AsymmetricFrustumParamsPOD &r_out
) noexcept {
    if (!p_proj16) {
        r_out.valid = 0u;
        return false;
    }
    const double m00 = p_proj16[0];
    const double m11 = p_proj16[5];
    const double m20 = p_proj16[8];
    const double m21 = p_proj16[9];

    if (std::abs(m00) < 1e-9 || std::abs(m11) < 1e-9 || p_near <= 0.0f) {
        r_out.valid = 0u;
        return false;
    }

    const double near_d = static_cast<double>(p_near);
    const double half_w = near_d / m00;
    const double half_h = near_d / m11;
    const double cx     = half_w * m20;
    const double cy     = half_h * m21;

    const double left   = cx - half_w;
    const double right  = cx + half_w;
    const double bottom = cy - half_h;
    const double top    = cy + half_h;

    r_out.left         = static_cast<float>(left);
    r_out.right        = static_cast<float>(right);
    r_out.bottom       = static_cast<float>(bottom);
    r_out.top          = static_cast<float>(top);
    r_out.near_plane   = p_near;
    r_out.far_plane    = std::max(p_far, p_near + 0.01f);
    r_out.frustum_size = static_cast<float>(std::abs(top - bottom));
    r_out.offset_x     = static_cast<float>(cx);
    r_out.offset_y     = static_cast<float>(cy);
    r_out.aspect       = (std::abs(top - bottom) > 1e-9)
        ? static_cast<float>(std::abs(right - left) / std::abs(top - bottom))
        : 1.0f;
    r_out.valid        = 1u;
    return true;
}

void compute_oblique_clip_matrix(
    const float p_proj16[16],
    const float p_clip_plane_cam[4],
    float r_out_proj16[16]
) noexcept {
    if (!p_proj16 || !p_clip_plane_cam || !r_out_proj16) {
        return;
    }
    std::memcpy(r_out_proj16, p_proj16, sizeof(float) * 16u);

    if (std::abs(p_proj16[0]) < 1e-7f || std::abs(p_proj16[5]) < 1e-7f || std::abs(p_proj16[14]) < 1e-7f) {
        return;
    }

    auto sgn = [](float v) noexcept -> float {
        if (v > 0.0f) return 1.0f;
        if (v < 0.0f) return -1.0f;
        return 0.0f;
    };

    const float qx = (sgn(p_clip_plane_cam[0]) + p_proj16[8]) / p_proj16[0];
    const float qy = (sgn(p_clip_plane_cam[1]) + p_proj16[9]) / p_proj16[5];
    const float qz = -1.0f;
    const float qw = (1.0f + p_proj16[10]) / p_proj16[14];

    const float dot_cq =
        p_clip_plane_cam[0] * qx +
        p_clip_plane_cam[1] * qy +
        p_clip_plane_cam[2] * qz +
        p_clip_plane_cam[3] * qw;

    if (std::abs(dot_cq) < 1e-6f) {
        return;
    }

    const float scale = 2.0f / dot_cq;
    r_out_proj16[2]  = p_clip_plane_cam[0] * scale;
    r_out_proj16[6]  = p_clip_plane_cam[1] * scale;
    r_out_proj16[10] = p_clip_plane_cam[2] * scale + 1.0f;
    r_out_proj16[14] = p_clip_plane_cam[3] * scale;
}

bool blend_camera_rigs_batch(
    const CameraRigStatePOD *p_rigs,
    size_t p_count,
    float p_time_sec,
    bool p_is_xr_active,
    CameraRigStatePOD &r_blended_out
) noexcept {
    if (!p_rigs || p_count == 0u) {
        return false;
    }

    int32_t max_priority = INT32_MIN;
    size_t active_count  = 0u;
    for (size_t i = 0u; i < p_count; ++i) {
        if ((p_rigs[i].flags & camera_rig_flags::ACTIVE) != 0u && p_rigs[i].weight > 1e-5f) {
            max_priority = std::max(max_priority, p_rigs[i].priority);
            ++active_count;
        }
    }
    if (active_count == 0u) {
        return false;
    }

    float total_weight = 0.0f;
    float pos[3]       = {0.0f, 0.0f, 0.0f};
    float rot[4]       = {0.0f, 0.0f, 0.0f, 0.0f};
    float ref_rot[4]   = {0.0f, 0.0f, 0.0f, 1.0f};
    bool has_ref_rot   = false;
    float fov_sum      = 0.0f;
    float near_sum     = 0.0f;
    float far_sum      = 0.0f;
    float trauma_max   = 0.0f;
    uint32_t seed_lo   = 1337u;
    uint8_t comfort    = static_cast<uint8_t>(XRComfortMode::HORIZON_LOCKED_NO_ROLL);
    uint8_t rig_mode   = static_cast<uint8_t>(CameraRigMode::STATIC);
    uint32_t flags_acc = camera_rig_flags::ACTIVE;

    for (size_t i = 0u; i < p_count; ++i) {
        const CameraRigStatePOD &r = p_rigs[i];
        if ((r.flags & camera_rig_flags::ACTIVE) == 0u || r.weight <= 1e-5f) {
            continue;
        }
        // Rigs in the dominant priority tier receive full weight; lower-priority rigs
        // fade out smoothly if dominant tier total weight is < 1.0.
        if (r.priority < max_priority) {
            continue;
        }
        const float w = std::max(0.0f, r.weight);
        total_weight += w;

        pos[0] += r.position[0] * w;
        pos[1] += r.position[1] * w;
        pos[2] += r.position[2] * w;
        fov_sum  += r.fov_deg * w;
        near_sum += r.near_plane * w;
        far_sum  += r.far_plane * w;

        float rq[4] = {r.rotation_xyzw[0], r.rotation_xyzw[1], r.rotation_xyzw[2], r.rotation_xyzw[3]};
        quat_normalize(rq);
        if (!has_ref_rot) {
            for (int k = 0; k < 4; ++k) ref_rot[k] = rq[k];
            has_ref_rot = true;
            comfort  = r.comfort_mode;
            rig_mode = r.rig_mode;
            seed_lo  = r.shake_seed_lo;
            flags_acc = r.flags;
        }
        const float dot = ref_rot[0] * rq[0] + ref_rot[1] * rq[1] + ref_rot[2] * rq[2] + ref_rot[3] * rq[3];
        const float sign = (dot < 0.0f) ? -1.0f : 1.0f;
        for (int k = 0; k < 4; ++k) {
            rot[k] += rq[k] * sign * w;
        }
        if ((r.flags & camera_rig_flags::ENABLE_SHAKE) != 0u) {
            trauma_max = std::max(trauma_max, r.shake_trauma);
        }
    }

    if (total_weight <= 1e-6f) {
        return false;
    }

    const float inv_w = 1.0f / total_weight;
    r_blended_out.position[0] = pos[0] * inv_w;
    r_blended_out.position[1] = pos[1] * inv_w;
    r_blended_out.position[2] = pos[2] * inv_w;
    r_blended_out.fov_deg     = fov_sum * inv_w;
    r_blended_out.near_plane  = std::max(0.001f, near_sum * inv_w);
    r_blended_out.far_plane   = std::max(r_blended_out.near_plane + 0.1f, far_sum * inv_w);
    r_blended_out.weight      = std::min(1.0f, total_weight);
    r_blended_out.priority    = max_priority;
    r_blended_out.flags       = flags_acc;
    r_blended_out.comfort_mode = comfort;
    r_blended_out.rig_mode    = rig_mode;
    r_blended_out.shake_seed_lo = seed_lo;
    r_blended_out.shake_trauma  = trauma_max;

    for (int k = 0; k < 4; ++k) r_blended_out.rotation_xyzw[k] = rot[k];
    quat_normalize(r_blended_out.rotation_xyzw);

    const auto xr_comfort = static_cast<XRComfortMode>(comfort);
    const bool allow_shake =
        (trauma_max > 1e-4f) &&
        (!p_is_xr_active || xr_comfort == XRComfortMode::FULL_6DOF);

    if (allow_shake) {
        float pos_off[3], rot_off[3];
        compute_camera_shake_offset(seed_lo, p_time_sec, trauma_max, pos_off, rot_off);
        r_blended_out.position[0] += pos_off[0];
        r_blended_out.position[1] += pos_off[1];
        r_blended_out.position[2] += pos_off[2];

        float q_shake[4], q_combined[4];
        quat_from_euler_yxz(rot_off[0], rot_off[1], rot_off[2], q_shake);
        quat_mul(r_blended_out.rotation_xyzw, q_shake, q_combined);
        quat_normalize(q_combined);
        for (int k = 0; k < 4; ++k) r_blended_out.rotation_xyzw[k] = q_combined[k];
    }

    if (p_is_xr_active) {
        quat_apply_xr_comfort(r_blended_out.rotation_xyzw, xr_comfort);
        r_blended_out.flags |= camera_rig_flags::XR_ACTIVE;
    } else {
        r_blended_out.flags &= ~camera_rig_flags::XR_ACTIVE;
    }

    return true;
}

uint32_t evaluate_frustum_cull_batch(
    const float *p_positions_xyz,
    size_t p_stride_floats,
    size_t p_count,
    const CameraFrustumPOD &p_frustum,
    float p_default_radius,
    bool p_use_w_as_radius,
    uint8_t *r_out_visible_mask
) noexcept {
    if (!p_positions_xyz || !r_out_visible_mask || p_stride_floats < 3u || p_count == 0u) {
        return 0u;
    }
    uint32_t visible = 0u;
    for (size_t i = 0u; i < p_count; ++i) {
        const float *p = p_positions_xyz + i * p_stride_floats;
        const float radius = (p_use_w_as_radius && p_stride_floats >= 4u) ? std::max(0.0f, p[3]) : p_default_radius;
        const bool pass = frustum_intersects_sphere(p_frustum, p[0], p[1], p[2], radius);
        r_out_visible_mask[i] = pass ? 1u : 0u;
        if (pass) ++visible;
    }
    return visible;
}

uint32_t evaluate_directional_alignment_batch(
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
) noexcept {
    if (!p_values || !r_out_mask || p_components < 2u || p_stride_floats < p_components || p_count == 0u) {
        return 0u;
    }
    const size_t dims = std::min<size_t>(p_components, 4u);
    uint32_t passed = 0u;

    if (p_op == DirectionalComparison::COLLINEAR_ALIGNMENT) {
        float ab[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float ab_len_sq = 0.0f;
        for (size_t d = 0u; d < dims; ++d) {
            ab[d] = p_line_end[d] - p_line_start[d];
            ab_len_sq += ab[d] * ab[d];
        }
        if (ab_len_sq <= 1e-12f) {
            ab_len_sq = 0.0f;
            for (size_t d = 0u; d < dims; ++d) {
                ab[d] = p_target_dir[d];
                ab_len_sq += ab[d] * ab[d];
            }
            if (ab_len_sq <= 1e-12f) {
                std::memset(r_out_mask, 0, p_count);
                return 0u;
            }
        }
        const float max_cross_sq = (p_alignment_tolerance * p_alignment_tolerance) * ab_len_sq;
        for (size_t i = 0u; i < p_count; ++i) {
            const float *p = p_values + i * p_stride_floats;
            float ap[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            for (size_t d = 0u; d < dims; ++d) ap[d] = p[d] - p_line_start[d];

            bool ok = false;
            if (dims == 3u) {
                const float cx = ap[1] * ab[2] - ap[2] * ab[1];
                const float cy = ap[2] * ab[0] - ap[0] * ab[2];
                const float cz = ap[0] * ab[1] - ap[1] * ab[0];
                ok = (cx * cx + cy * cy + cz * cz) <= max_cross_sq;
            } else {
                float ap_len_sq = 0.0f;
                float dot_ap_ab = 0.0f;
                for (size_t d = 0u; d < dims; ++d) {
                    ap_len_sq += ap[d] * ap[d];
                    dot_ap_ab += ap[d] * ab[d];
                }
                const float ortho_num = std::max(0.0f, ap_len_sq * ab_len_sq - dot_ap_ab * dot_ap_ab);
                ok = ortho_num <= max_cross_sq;
            }
            r_out_mask[i] = ok ? 1u : 0u;
            if (ok) ++passed;
        }
        return passed;
    }

    for (size_t i = 0u; i < p_count; ++i) {
        const float *p = p_values + i * p_stride_floats;
        float dot = 0.0f;
        for (size_t d = 0u; d < dims; ++d) {
            dot += p[d] * p_target_dir[d];
        }
        bool ok = false;
        switch (p_op) {
            case DirectionalComparison::WITHIN_ANGLE:      ok = dot >= p_angle_cos_threshold; break;
            case DirectionalComparison::OUTSIDE_ANGLE:     ok = dot < p_angle_cos_threshold; break;
            case DirectionalComparison::FACING_EACH_OTHER: ok = dot <= -p_angle_cos_threshold; break;
            case DirectionalComparison::PERPENDICULAR:     ok = std::abs(dot) <= p_angle_cos_threshold; break;
            case DirectionalComparison::COLLINEAR_ALIGNMENT:
            default: break;
        }
        r_out_mask[i] = ok ? 1u : 0u;
        if (ok) ++passed;
    }
    return passed;
}

} // namespace ideam::core::cinematography
