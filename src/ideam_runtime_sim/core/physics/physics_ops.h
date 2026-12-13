#pragma once

/**
 * @file physics_ops.h
 * @brief Coarse `IDEAM_RUNTIME_SIM_API` XPBD soft-body, rope-chain, boundary, and symplectic Euler
 *        simulation kernels for `ideam_runtime_sim/core/physics/`.
 *
 * Pure C++26 DOD implementation compiled under `pure_core_env` with zero `godot_cpp`
 * dependencies and zero inner-loop heap allocations.
 */

#include "export.h"
#include "core/physics/physics_common.h"

#include <glm/glm.hpp>

#include <cstdint>

namespace ideam::core::physics {

/**
 * @brief Advances an Extended Position-Based Dynamics (XPBD) vertex soft-body mesh by one step
 *        using caller-provided scratch space (zero heap allocations).
 *
 * @param p_inout_positions Contiguous vertex positions (`>= p_vertex_count`).
 * @param p_inout_velocities Contiguous vertex velocities (`>= p_vertex_count`).
 * @param p_rest_positions Optional rest-pose vertex positions for edge rest lengths and shape matching.
 * @param p_triangle_indices Optional triangle vertex index triplets (`3 * p_triangle_count` entries).
 * @param p_vertex_count Number of active vertices.
 * @param p_triangle_count Number of active triangles.
 * @param p_scratch_pred_positions Caller-owned scratch buffer of at least `p_vertex_count` `glm::vec3`s.
 * @param p_params XPBD gravity, compliance, shape matching, pressure, damping, dt, and iterations.
 */
IDEAM_RUNTIME_SIM_API void step_xpbd_soft_body(
    glm::vec3 *p_inout_positions,
    glm::vec3 *p_inout_velocities,
    const glm::vec3 *p_rest_positions,
    const int32_t *p_triangle_indices,
    int32_t p_vertex_count,
    int32_t p_triangle_count,
    glm::vec3 *p_scratch_pred_positions,
    const XPBDSoftBodyParamsPOD &p_params
) noexcept;

/**
 * @brief Integrates and projects XPBD distance constraints along an open chain of
 *        `PhysicsRopeConstraintPOD` links in place (zero heap allocations).
 *
 * @param p_links Contiguous array of rope links (`>= p_link_count`).
 * @param p_link_count Number of links in the chain (`>= 2`).
 * @param p_gravity External acceleration vector (m/s^2).
 * @param p_dt Simulation timestep (seconds).
 * @param p_solver_iterations Gauss-Seidel constraint projection passes `[1, 64]`.
 * @param p_pin_start When `true`, forces link `0` inverse mass to `0` during projection.
 * @param p_pin_end When `true`, forces link `p_link_count - 1` inverse mass to `0` during projection.
 */
IDEAM_RUNTIME_SIM_API void solve_rope_chain_xpbd(
    PhysicsRopeConstraintPOD *p_links,
    int32_t p_link_count,
    const glm::vec3 &p_gravity,
    float p_dt,
    int32_t p_solver_iterations,
    bool p_pin_start,
    bool p_pin_end
) noexcept;

/**
 * @brief Enforces 3D AABB boundary constraints (`CLAMP`, `WRAP`, `BOUNCE`) across contiguous
 *        position and optional velocity arrays.
 *
 * @param p_inout_positions Contiguous positions (`>= p_count`).
 * @param p_inout_velocities Optional contiguous velocities (`>= p_count`, read/updated for `BOUNCE`).
 * @param p_count Number of elements to process.
 * @param p_bounds_min Minimum AABB corner.
 * @param p_bounds_max Maximum AABB corner.
 * @param p_mode Boundary resolution mode.
 * @param p_bounce_dampening Velocity bounce multiplier on boundary impact.
 */
IDEAM_RUNTIME_SIM_API void evaluate_boundary_constraints_batch(
    glm::vec3 *p_inout_positions,
    glm::vec3 *p_inout_velocities,
    int64_t p_count,
    const glm::vec3 &p_bounds_min,
    const glm::vec3 &p_bounds_max,
    BoundaryMode p_mode,
    float p_bounce_dampening
) noexcept;

/**
 * @brief Performs contiguous symplectic Euler position integration (`dst = src + vel * dt`).
 *
 * @param p_src_positions Source positions (`>= p_count`).
 * @param p_dst_positions Destination positions (`>= p_count`, may alias `p_src_positions`).
 * @param p_velocities Velocities (`>= p_count`).
 * @param p_count Number of elements to integrate.
 * @param p_dt Effective timestep (seconds).
 */
IDEAM_RUNTIME_SIM_API void integrate_symplectic_euler_batch(
    const glm::vec3 *p_src_positions,
    glm::vec3 *p_dst_positions,
    const glm::vec3 *p_velocities,
    int64_t p_count,
    float p_dt
) noexcept;

} // namespace ideam::core::physics
