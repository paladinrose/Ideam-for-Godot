#include "core/animation/animation_ops.h"

#include <algorithm>
#include <cmath>

namespace ideam::core::animation {

TwoBoneIKResultPOD solve_two_bone_ik(
    const glm::vec3 &p_root_pos,
    const glm::vec3 &p_mid_pos,
    const glm::vec3 &p_tip_pos,
    const glm::vec3 &p_target_pos,
    const glm::vec3 &p_pole_pos,
    float p_upper_len,
    float p_lower_len,
    float p_soft_reach_ratio,
    float p_ik_weight,
    float p_twist_angle_rad
) noexcept {
    TwoBoneIKResultPOD out{};
    out.is_valid = 1u;

    const glm::vec3 orig_u = p_mid_pos - p_root_pos;
    const glm::vec3 orig_l = p_tip_pos - p_mid_pos;

    const float l1 = (p_upper_len > 1e-5f) ? p_upper_len : std::max(1e-5f, glm::length(orig_u));
    const float l2 = (p_lower_len > 1e-5f) ? p_lower_len : std::max(1e-5f, glm::length(orig_l));
    const float max_reach = l1 + l2;
    const float min_reach = std::max(1e-4f, std::abs(l1 - l2) + 1e-4f);

    const glm::vec3 to_target = p_target_pos - p_root_pos;
    float dist = glm::length(to_target);
    const glm::vec3 dir = (dist > 1e-6f)
        ? (to_target * (1.0f / dist))
        : glm::vec3(0.0f, -1.0f, 0.0f);

    // Soft-reach exponential damping near full extension to prevent knee/elbow snapping.
    const float soft_ratio = std::clamp(p_soft_reach_ratio, 0.5f, 1.0f);
    const float soft_start = max_reach * soft_ratio;
    if (dist > soft_start && max_reach > soft_start + 1e-5f) {
        const float soft_span = max_reach - soft_start;
        const float excess    = dist - soft_start;
        dist = soft_start + soft_span * (1.0f - std::exp(-excess / soft_span));
    }
    dist = std::clamp(dist, min_reach, std::max(min_reach, max_reach - 1e-4f));

    // Law of Cosines: cos(alpha) = (L1^2 + d^2 - L2^2) / (2 * L1 * d)
    const float cos_alpha = std::clamp(
        (l1 * l1 + dist * dist - l2 * l2) / (2.0f * l1 * dist),
        -1.0f, 1.0f
    );
    const float sin_alpha = std::sqrt(std::max(0.0f, 1.0f - cos_alpha * cos_alpha));

    // Construct orthonormal bend frame from target ray and pole offset.
    const glm::vec3 to_pole = p_pole_pos - p_root_pos;
    glm::vec3 bend_dir = to_pole - dir * glm::dot(to_pole, dir);
    const float bend_len_sq = glm::dot(bend_dir, bend_dir);
    if (bend_len_sq > 1e-8f) {
        bend_dir *= (1.0f / std::sqrt(bend_len_sq));
    } else {
        const glm::vec3 fallback_axis = (std::abs(dir.x) < 0.9f)
            ? glm::vec3(1.0f, 0.0f, 0.0f)
            : glm::vec3(0.0f, 1.0f, 0.0f);
        bend_dir = safe_normalize_vec3(glm::cross(dir, fallback_axis), glm::vec3(0.0f, 0.0f, 1.0f));
    }

    if (std::abs(p_twist_angle_rad) > 1e-6f) {
        const float cos_tw = std::cos(p_twist_angle_rad);
        const float sin_tw = std::sin(p_twist_angle_rad);
        const glm::vec3 ortho_b = glm::cross(dir, bend_dir);
        bend_dir = safe_normalize_vec3(bend_dir * cos_tw + ortho_b * sin_tw, bend_dir);
    }

    const glm::vec3 solved_p1 = p_root_pos + (dir * cos_alpha + bend_dir * sin_alpha) * l1;
    const glm::vec3 solved_p2 = p_root_pos + dir * dist;

    const float weight = std::clamp(p_ik_weight, 0.0f, 1.0f);
    out.mid_pos = p_mid_pos + (solved_p1 - p_mid_pos) * weight;
    out.tip_pos = p_tip_pos + (solved_p2 - p_tip_pos) * weight;
    out.solved_distance = dist;

    const glm::vec3 new_u = safe_normalize_vec3(out.mid_pos - p_root_pos, glm::vec3(0.0f, -1.0f, 0.0f));
    const glm::vec3 new_l = safe_normalize_vec3(out.tip_pos - out.mid_pos, new_u);
    const glm::quat q_root = shortest_arc_quat(orig_u, new_u);
    const glm::quat q_mid  = shortest_arc_quat(orig_l, new_l);
    out.root_rot_xyzw = glm::vec4(q_root.x, q_root.y, q_root.z, q_root.w);
    out.mid_rot_xyzw  = glm::vec4(q_mid.x,  q_mid.y,  q_mid.z,  q_mid.w);
    return out;
}

void solve_fabrik_chain(
    glm::vec3 *p_inout_positions,
    const float *p_segment_lengths,
    int32_t p_joint_count,
    const glm::vec3 &p_target_pos,
    float p_tolerance,
    float p_max_cone_angle_cos,
    uint16_t p_max_iterations,
    bool p_lock_root
) noexcept {
    if (!p_inout_positions || !p_segment_lengths || p_joint_count < 2) {
        return;
    }

    glm::vec3 *const p = p_inout_positions;
    const float tol_sq = p_tolerance * p_tolerance;
    const float sin_max_cone = (p_max_cone_angle_cos > -0.9999f)
        ? std::sqrt(std::max(0.0f, 1.0f - p_max_cone_angle_cos * p_max_cone_angle_cos))
        : 0.0f;

    float total_reach = 0.0f;
    for (int32_t k = 0; k < p_joint_count - 1; ++k) {
        total_reach += std::max(1e-5f, p_segment_lengths[k]);
    }

    const glm::vec3 root_origin = p[0];
    const glm::vec3 to_target   = p_target_pos - root_origin;
    const float dist_to_target  = glm::length(to_target);

    if (p_lock_root && dist_to_target >= total_reach) {
        const glm::vec3 dir = (dist_to_target > 1e-6f)
            ? (to_target * (1.0f / dist_to_target))
            : glm::vec3(0.0f, 1.0f, 0.0f);
        for (int32_t k = 0; k < p_joint_count - 1; ++k) {
            p[k + 1] = p[k] + dir * std::max(1e-5f, p_segment_lengths[k]);
        }
        return;
    }

    const uint16_t iters = std::max<uint16_t>(1u, p_max_iterations);
    for (uint16_t iter = 0; iter < iters; ++iter) {
        const glm::vec3 err = p[p_joint_count - 1] - p_target_pos;
        if (glm::dot(err, err) <= tol_sq) {
            break;
        }

        // Backward reaching (tip -> root)
        p[p_joint_count - 1] = p_target_pos;
        for (int32_t k = p_joint_count - 2; k >= 0; --k) {
            const glm::vec3 diff = p[k] - p[k + 1];
            const float d = glm::length(diff);
            const glm::vec3 dir = (d > 1e-6f) ? (diff * (1.0f / d)) : glm::vec3(0.0f, 1.0f, 0.0f);
            p[k] = p[k + 1] + dir * std::max(1e-5f, p_segment_lengths[k]);
        }

        if (!p_lock_root) {
            break;
        }

        // Forward reaching (root -> tip) with optional conical constraint
        p[0] = root_origin;
        for (int32_t k = 0; k < p_joint_count - 1; ++k) {
            const glm::vec3 diff = p[k + 1] - p[k];
            const float d = glm::length(diff);
            glm::vec3 dir = (d > 1e-6f) ? (diff * (1.0f / d)) : glm::vec3(0.0f, 1.0f, 0.0f);

            if (p_max_cone_angle_cos > -0.9999f && k > 0) {
                const glm::vec3 prev_seg = p[k] - p[k - 1];
                const float prev_len = glm::length(prev_seg);
                if (prev_len > 1e-6f) {
                    const glm::vec3 prev_dir = prev_seg * (1.0f / prev_len);
                    const float cos_ang = glm::dot(dir, prev_dir);
                    if (cos_ang < p_max_cone_angle_cos) {
                        glm::vec3 perp = dir - prev_dir * cos_ang;
                        const float perp_len = glm::length(perp);
                        if (perp_len > 1e-6f) {
                            perp *= (1.0f / perp_len);
                            dir = safe_normalize_vec3(
                                prev_dir * p_max_cone_angle_cos + perp * sin_max_cone,
                                prev_dir
                            );
                        } else {
                            dir = prev_dir;
                        }
                    }
                }
            }

            p[k + 1] = p[k] + dir * std::max(1e-5f, p_segment_lengths[k]);
        }
    }
}

void step_spring_bone(
    glm::vec3 &p_inout_tip_pos,
    glm::vec3 &p_inout_velocity,
    const glm::vec3 &p_rest_tip_pos,
    const glm::vec3 &p_parent_pos,
    const SpringBoneParamsPOD &p_params,
    const glm::vec4 *p_colliders,
    int32_t p_collider_count
) noexcept {
    if (p_params.dt <= 1e-7f) {
        return;
    }
    const float inv_dt = 1.0f / p_params.dt;

    const glm::vec3 spring_accel =
        (p_rest_tip_pos - p_inout_tip_pos) * p_params.stiffness
        - (p_inout_velocity * p_params.damping)
        + p_params.external_force;
    p_inout_velocity += spring_accel * p_params.dt;
    glm::vec3 next_tip = p_inout_tip_pos + p_inout_velocity * p_params.dt;

    if (p_colliders && p_collider_count > 0) {
        for (int32_t c = 0; c < p_collider_count; ++c) {
            const glm::vec4 &sph = p_colliders[c];
            const glm::vec3 center(sph.x, sph.y, sph.z);
            const float combined_r = std::max(0.0f, sph.w) + p_params.tip_radius;
            const glm::vec3 diff = next_tip - center;
            const float dist_sq = glm::dot(diff, diff);
            if (dist_sq < combined_r * combined_r) {
                if (dist_sq > 1e-10f) {
                    next_tip = center + diff * (combined_r / std::sqrt(dist_sq));
                } else {
                    next_tip = center + glm::vec3(0.0f, combined_r, 0.0f);
                }
            }
        }
    }

    if (p_params.has_parent != 0u) {
        const float target_len = std::max(p_params.min_bone_length, p_params.bone_length);
        glm::vec3 dir = next_tip - p_parent_pos;
        const float len = glm::length(dir);
        if (len > 1e-6f) {
            dir *= (1.0f / len);

            if (p_params.max_angle_cos > -0.9999f) {
                const glm::vec3 rest_vec = p_rest_tip_pos - p_parent_pos;
                const float rest_len = glm::length(rest_vec);
                if (rest_len > 1e-6f) {
                    const glm::vec3 rest_dir = rest_vec * (1.0f / rest_len);
                    const float cos_theta = glm::dot(dir, rest_dir);
                    if (cos_theta < p_params.max_angle_cos) {
                        const float sin_max_angle = std::sqrt(std::max(0.0f, 1.0f - p_params.max_angle_cos * p_params.max_angle_cos));
                        glm::vec3 perp = dir - rest_dir * cos_theta;
                        const float perp_len = glm::length(perp);
                        if (perp_len > 1e-6f) {
                            perp *= (1.0f / perp_len);
                            dir = safe_normalize_vec3(
                                rest_dir * p_params.max_angle_cos + perp * sin_max_angle,
                                rest_dir
                            );
                        } else {
                            dir = rest_dir;
                        }
                    }
                }
            }

            next_tip = p_parent_pos + dir * target_len;
        } else {
            next_tip = p_parent_pos + glm::vec3(0.0f, -target_len, 0.0f);
        }
    }

    p_inout_velocity = (next_tip - p_inout_tip_pos) * inv_dt;
    p_inout_tip_pos  = next_tip;
}

void evaluate_pd_synchronizer_step(
    glm::vec3 *p_inout_pos,
    const glm::vec3 *p_tgt_pos,
    glm::vec3 *p_inout_lin_vel,
    glm::quat *p_inout_rot,
    const glm::quat *p_tgt_rot,
    glm::vec3 *p_inout_ang_vel,
    const PhysicalAnimatorSyncPod &p_cfg,
    float p_dt,
    glm::vec3 *p_out_linear_force,
    glm::vec3 *p_out_angular_torque
) noexcept {
    if (p_out_linear_force) *p_out_linear_force = glm::vec3(0.0f);
    if (p_out_angular_torque) *p_out_angular_torque = glm::vec3(0.0f);

    if (p_cfg.is_active == 0u || p_dt <= 1e-7f) {
        return;
    }
    const float w = std::clamp(p_cfg.blend_weight, 0.0f, 1.0f);
    if (w <= 1e-5f) {
        return;
    }

    // 1. Linear Position PD Force Step
    if (p_inout_pos && p_tgt_pos) {
        const glm::vec3 cur_v = p_inout_lin_vel ? *p_inout_lin_vel : glm::vec3(0.0f);
        const glm::vec3 raw_force =
            (*p_tgt_pos - *p_inout_pos) * p_cfg.position_spring
            - cur_v * p_cfg.position_damper;
        const glm::vec3 clamped_force = clamp_vec3_magnitude(
            raw_force * w,
            p_cfg.position_min_force,
            p_cfg.position_max_force
        );
        if (p_out_linear_force) {
            *p_out_linear_force = clamped_force;
        }
        if (p_inout_lin_vel) {
            *p_inout_lin_vel += clamped_force * p_dt;
            *p_inout_pos += *p_inout_lin_vel * p_dt;
        } else {
            const float lerp_t = std::clamp(p_cfg.position_spring * p_dt * p_dt * w, 0.0f, 1.0f);
            *p_inout_pos = glm::mix(*p_inout_pos, *p_tgt_pos, lerp_t);
        }
    }

    // 2. Angular Rotation PD Torque Step
    if (p_inout_rot && p_tgt_rot) {
        const glm::quat qc = glm::normalize(*p_inout_rot);
        glm::quat qt = glm::normalize(*p_tgt_rot);
        glm::quat q_err = glm::normalize(qt * glm::inverse(qc));
        if (q_err.w < 0.0f) {
            q_err = -q_err;
            qt = -qt;
        }

        const float angle = 2.0f * std::acos(std::clamp(q_err.w, -1.0f, 1.0f));
        const float sin_half = std::sqrt(std::max(0.0f, 1.0f - q_err.w * q_err.w));
        const glm::vec3 axis = (sin_half > 1e-5f)
            ? (glm::vec3(q_err.x, q_err.y, q_err.z) / sin_half)
            : glm::vec3(0.0f);
        const glm::vec3 axis_angle = axis * angle;

        const glm::vec3 omega = p_inout_ang_vel ? *p_inout_ang_vel : glm::vec3(0.0f);
        const glm::vec3 raw_torque =
            axis_angle * p_cfg.rotation_spring
            - omega * p_cfg.rotation_damper;
        const glm::vec3 clamped_torque = clamp_vec3_magnitude(
            raw_torque * w,
            p_cfg.rotation_min_torque,
            p_cfg.rotation_max_torque
        );
        if (p_out_angular_torque) {
            *p_out_angular_torque = clamped_torque;
        }
        if (p_inout_ang_vel) {
            *p_inout_ang_vel += clamped_torque * p_dt;
        }

        const float slerp_t = std::clamp(p_cfg.rotation_spring * p_dt * p_dt * w, 0.0f, 1.0f);
        *p_inout_rot = glm::normalize(glm::slerp(qc, qt, slerp_t));
    }
}

} // namespace ideam::core::animation
