#include "core/physics/physics_ops.h"

#include <algorithm>
#include <cmath>

namespace ideam::core::physics {

void step_xpbd_soft_body(
    glm::vec3 *p_inout_positions,
    glm::vec3 *p_inout_velocities,
    const glm::vec3 *p_rest_positions,
    const int32_t *p_triangle_indices,
    int32_t p_vertex_count,
    int32_t p_triangle_count,
    glm::vec3 *p_scratch_pred_positions,
    const XPBDSoftBodyParamsPOD &p_params
) noexcept {
    if (!p_inout_positions || !p_inout_velocities || !p_scratch_pred_positions || p_vertex_count <= 0) {
        return;
    }

    const float dt = (p_params.dt > 1e-5f) ? std::min(0.05f, p_params.dt) : (1.0f / 60.0f);
    const float damp = std::clamp(1.0f - p_params.velocity_damping, 0.0f, 1.0f);
    const float compliance = std::max(0.0f, p_params.edge_compliance);
    const float alpha_tilde = compliance / (dt * dt);
    const int32_t iterations = std::clamp<int32_t>(p_params.solver_iterations, 1, 32);
    const float shape_stiff = std::clamp(p_params.shape_matching_stiffness, 0.0f, 1.0f);

    // 1. Symplectic Euler prediction
    glm::vec3 centroid(0.0f);
    for (int32_t i = 0; i < p_vertex_count; ++i) {
        p_inout_velocities[i] = (p_inout_velocities[i] + p_params.gravity * dt) * damp;
        p_scratch_pred_positions[i] = p_inout_positions[i] + p_inout_velocities[i] * dt;
        centroid += p_scratch_pred_positions[i];
    }
    centroid /= static_cast<float>(p_vertex_count);

    // 2. XPBD Constraint Projection Iterations
    const float inv_iters = 1.0f / static_cast<float>(iterations);
    for (int32_t iter = 0; iter < iterations; ++iter) {
        if (p_triangle_indices && p_triangle_count > 0) {
            for (int32_t t = 0; t < p_triangle_count; ++t) {
                const int32_t i0 = p_triangle_indices[t * 3 + 0];
                const int32_t i1 = p_triangle_indices[t * 3 + 1];
                const int32_t i2 = p_triangle_indices[t * 3 + 2];
                if (i0 < 0 || i0 >= p_vertex_count ||
                    i1 < 0 || i1 >= p_vertex_count ||
                    i2 < 0 || i2 >= p_vertex_count) {
                    continue;
                }

                const int32_t pairs[3][2] = {{i0, i1}, {i1, i2}, {i2, i0}};
                for (int e = 0; e < 3; ++e) {
                    const int32_t a = pairs[e][0];
                    const int32_t b = pairs[e][1];
                    const glm::vec3 d = p_scratch_pred_positions[b] - p_scratch_pred_positions[a];
                    const float len = glm::length(d);
                    if (len < 1e-6f) {
                        continue;
                    }

                    const float rest_len = p_rest_positions
                        ? glm::length(p_rest_positions[b] - p_rest_positions[a])
                        : len;
                    const float c_err = len - rest_len;
                    const float dlambda = -c_err / (2.0f + alpha_tilde);
                    const glm::vec3 corr = (d / len) * dlambda;
                    p_scratch_pred_positions[a] -= corr;
                    p_scratch_pred_positions[b] += corr;
                }
            }
        }

        for (int32_t i = 0; i < p_vertex_count; ++i) {
            if (p_rest_positions && shape_stiff > 0.0f) {
                p_scratch_pred_positions[i] = glm::mix(
                    p_scratch_pred_positions[i],
                    p_rest_positions[i],
                    shape_stiff * inv_iters
                );
            }
            if (std::abs(p_params.volume_pressure) > 1e-6f) {
                const glm::vec3 diff = p_scratch_pred_positions[i] - centroid;
                const float diff_len = glm::length(diff);
                const glm::vec3 radial = (diff_len > 1e-6f) ? (diff / diff_len) : glm::vec3(0.0f);
                p_scratch_pred_positions[i] += radial * (p_params.volume_pressure * dt * inv_iters);
            }
        }
    }

    // 3. Velocity derivation & position commit
    const float inv_dt = 1.0f / dt;
    for (int32_t i = 0; i < p_vertex_count; ++i) {
        p_inout_velocities[i] = (p_scratch_pred_positions[i] - p_inout_positions[i]) * inv_dt;
        p_inout_positions[i]  = p_scratch_pred_positions[i];
    }
}

void solve_rope_chain_xpbd(
    PhysicsRopeConstraintPOD *p_links,
    int32_t p_link_count,
    const glm::vec3 &p_gravity,
    float p_dt,
    int32_t p_solver_iterations,
    bool p_pin_start,
    bool p_pin_end
) noexcept {
    if (!p_links || p_link_count < 2) {
        return;
    }

    const float dt = (p_dt > 1e-5f) ? std::min(0.05f, p_dt) : (1.0f / 60.0f);
    const float inv_dt = 1.0f / dt;
    const float inv_dt2 = inv_dt * inv_dt;
    const int32_t iterations = std::clamp<int32_t>(p_solver_iterations, 1, 64);

    // Reuse p_links[i].velocity temporarily as delta storage? No, store previous positions
    // by advancing in-place after storing prev = pos - vel*dt? Instead, we store prev_pos
    // before prediction? Without an extra buffer, XPBD velocity derivation needs prev_pos.
    // Wait: pos_prev = pos_before_pred. Since we only have p_links[], for small/arbitrary chains
    // without heap allocation: note that pos_pred - pos_prev == vel_old * dt + delta_x,
    // so new_vel = (vel_old + gravity*dt)*damp + (sum_delta_x / dt)!
    // That is algebraically identical to (pos_new - pos_prev) / dt with zero scratch memory!
    for (int32_t i = 0; i < p_link_count; ++i) {
        const float w = (i == 0 && p_pin_start) || (i == p_link_count - 1 && p_pin_end)
            ? 0.0f
            : std::max(0.0f, p_links[i].inv_mass);
        if (w <= 0.0f) {
            p_links[i].velocity = glm::vec3(0.0f);
            continue;
        }
        const float damp = std::clamp(1.0f - p_links[i].damping, 0.0f, 1.0f);
        p_links[i].velocity = (p_links[i].velocity + p_gravity * dt) * damp;
        p_links[i].position += p_links[i].velocity * dt;
    }

    for (int32_t iter = 0; iter < iterations; ++iter) {
        for (int32_t i = 0; i + 1 < p_link_count; ++i) {
            PhysicsRopeConstraintPOD &a = p_links[i];
            PhysicsRopeConstraintPOD &b = p_links[i + 1];

            const float w_a = (i == 0 && p_pin_start) ? 0.0f : std::max(0.0f, a.inv_mass);
            const float w_b = (i + 1 == p_link_count - 1 && p_pin_end) ? 0.0f : std::max(0.0f, b.inv_mass);
            const float w_sum = w_a + w_b;
            if (w_sum <= 1e-8f) {
                continue;
            }

            const glm::vec3 d = b.position - a.position;
            const float len = glm::length(d);
            if (len < 1e-6f) {
                continue;
            }

            const float rest = std::max(1e-4f, a.rest_length);
            const float c_err = len - rest;
            const float alpha_tilde = std::max(0.0f, a.compliance) * inv_dt2;
            const float dlambda = -c_err / (w_sum + alpha_tilde);
            const glm::vec3 dir = d / len;

            const glm::vec3 dx_a = -dir * (dlambda * w_a);
            const glm::vec3 dx_b =  dir * (dlambda * w_b);
            a.position += dx_a;
            b.position += dx_b;
            a.velocity += dx_a * inv_dt;
            b.velocity += dx_b * inv_dt;
        }
    }
}

void evaluate_boundary_constraints_batch(
    glm::vec3 *p_inout_positions,
    glm::vec3 *p_inout_velocities,
    int64_t p_count,
    const glm::vec3 &p_bounds_min,
    const glm::vec3 &p_bounds_max,
    BoundaryMode p_mode,
    float p_bounce_dampening
) noexcept {
    if (!p_inout_positions || p_count <= 0) {
        return;
    }

    for (int64_t i = 0; i < p_count; ++i) {
        glm::vec3 &pos = p_inout_positions[i];
        glm::vec3 *vel = p_inout_velocities ? &p_inout_velocities[i] : nullptr;
        bool modified = false;

        pos.x = resolve_boundary_axis(pos.x, p_bounds_min.x, p_bounds_max.x, p_mode, p_bounce_dampening, vel ? &vel->x : nullptr, modified);
        pos.y = resolve_boundary_axis(pos.y, p_bounds_min.y, p_bounds_max.y, p_mode, p_bounce_dampening, vel ? &vel->y : nullptr, modified);
        pos.z = resolve_boundary_axis(pos.z, p_bounds_min.z, p_bounds_max.z, p_mode, p_bounce_dampening, vel ? &vel->z : nullptr, modified);
    }
}

void integrate_symplectic_euler_batch(
    const glm::vec3 *p_src_positions,
    glm::vec3 *p_dst_positions,
    const glm::vec3 *p_velocities,
    int64_t p_count,
    float p_dt
) noexcept {
    if (!p_src_positions || !p_dst_positions || !p_velocities || p_count <= 0) {
        return;
    }

    for (int64_t i = 0; i < p_count; ++i) {
        p_dst_positions[i] = p_src_positions[i] + (p_velocities[i] * p_dt);
    }
}

} // namespace ideam::core::physics
