#pragma once

/**
 * @file navigation_ops.h
 * @brief Coarse `IDEAM_RUNTIME_SIM_API` flow-field, influence-map, spatial-hash,
 *        and Boids/ORCA crowd steering batch kernels for `ideam_runtime_sim/core/navigation/`.
 *
 * Pure C++26 DOD implementation compiled under `pure_core_env` with zero `godot_cpp`
 * dependencies. All `*_range` kernels are thread-safe for parallel `WorkerThreadPool`
 * slicing over disjoint output slices.
 */

#include "export.h"
#include "core/navigation/navigation_common.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ideam::core::navigation {

/**
 * @brief Reusable O(N) counting-sort flat spatial hash grid for 2D crowd neighborhoods.
 *
 * Callers own and reuse a `CrowdSpatialGrid` instance across frames so vector capacities
 * stabilize with zero steady-state heap allocations.
 */
struct CrowdSpatialGrid {
    std::vector<uint32_t> cell_counts;
    std::vector<uint32_t> cell_starts;
    std::vector<uint32_t> cell_cursors;
    std::vector<uint32_t> sorted_indices;
    float cell_size = 4.0f;
    float inv_cell_size = 0.25f;
    uint32_t table_size = 0u;
    uint32_t table_mask = 0u;
    NavigationSpaceMode space_mode = NavigationSpaceMode::NAV_SPACE_3D_XZ;
};

/**
 * @brief Computes contiguous Dijkstra/Eikonal integration costs and unit 2D flow vectors
 *        from a dense `uint8_t` traversal cost grid and goal cell indices.
 *
 * Cells with `cost == FLOW_CELL_IMPASSABLE` (`255`) act as solid obstacles, and diagonal
 * transitions prevent corner cutting when either adjacent cardinal cell is impassable.
 *
 * @param p_cost_grid Input `width * height` cell cost buffer (`1..254` walkable, `255` blocked).
 * @param p_goal_cells Flat cell indices (`y * width + x`) treated as zero-cost targets.
 * @param p_desc Grid dimensions, cell size, diagonal cost, and space mode.
 * @param p_out_integration Output `width * height` integration distance buffer.
 * @param p_out_flow_vectors Output `width * height` unit 2D flow-direction buffer.
 */
IDEAM_RUNTIME_SIM_API void build_flow_field_integration_and_vectors(
    const uint8_t *p_cost_grid,
    std::span<const int32_t> p_goal_cells,
    const FlowFieldGridDescPOD &p_desc,
    float *p_out_integration,
    glm::vec2 *p_out_flow_vectors
);

/**
 * @brief Thread-safe range kernel sampling a baked flow field into agent velocities.
 *
 * @param p_positions Contiguous agent positions.
 * @param p_flow_vectors Contiguous 2D flow vector grid (`width * height`).
 * @param p_desc Flow field descriptor.
 * @param p_desired_speed Target flow speed multiplier (m/s).
 * @param p_blend_weight Blend weight in `[0, 1]` between existing velocity and flow velocity.
 * @param p_inout_velocities Contiguous agent velocity buffer updated on `[p_start, p_start + p_count)`.
 * @param p_start Start element index.
 * @param p_count Number of elements in slice.
 */
IDEAM_RUNTIME_SIM_API void sample_flow_field_range(
    const glm::vec3 *p_positions,
    const glm::vec2 *p_flow_vectors,
    const FlowFieldGridDescPOD &p_desc,
    float p_desired_speed,
    float p_blend_weight,
    glm::vec3 *p_inout_velocities,
    size_t p_start,
    size_t p_count
) noexcept;

/**
 * @brief Stamps a batch of radial influence impulses into a contiguous 2D float grid.
 *
 * @param p_grid Mutable `width * height` influence grid.
 * @param p_desc Grid descriptor and min/max value bounds.
 * @param p_stamps Radial stamp entries.
 */
IDEAM_RUNTIME_SIM_API void stamp_influence_batch(
    float *p_grid,
    const InfluenceMapDescPOD &p_desc,
    std::span<const InfluenceStampPOD> p_stamps
) noexcept;

/**
 * @brief Thread-safe row-sliced 5-point Laplacian diffusion and exponential/linear decay step.
 *
 * @param p_src_grid Read-only source `width * height` buffer.
 * @param p_dst_grid Disjoint output `width * height` buffer (`[p_row_start, p_row_end)` written).
 * @param p_desc Diffusion, decay, dt, and clamp bounds.
 * @param p_row_start Inclusive start row index.
 * @param p_row_end Exclusive end row index.
 */
IDEAM_RUNTIME_SIM_API void step_influence_map_diffusion_decay_range(
    const float *p_src_grid,
    float *p_dst_grid,
    const InfluenceMapDescPOD &p_desc,
    int32_t p_row_start,
    int32_t p_row_end
) noexcept;

/**
 * @brief Thread-safe range kernel combining two influence grids (`clamp(a * w_a + b * w_b)`).
 */
IDEAM_RUNTIME_SIM_API void combine_influence_maps_range(
    const float *p_a,
    const float *p_b,
    float p_weight_a,
    float p_weight_b,
    float p_min_val,
    float p_max_val,
    float *p_out,
    size_t p_start,
    size_t p_count
) noexcept;

/**
 * @brief Rebuilds a `CrowdSpatialGrid` via O(N) counting sort over active agent positions.
 *
 * Must be called on a single thread prior to parallel `step_crowd_steering_range` dispatch.
 */
IDEAM_RUNTIME_SIM_API void build_crowd_spatial_grid(
    const glm::vec3 *p_positions,
    uint32_t p_count,
    float p_cell_size,
    NavigationSpaceMode p_mode,
    CrowdSpatialGrid &r_grid
);

/**
 * @brief Thread-safe range kernel evaluating Boids, 2D ORCA linear-program avoidance,
 *        Hybrid Boids+ORCA, or Flow-Only steering over `[p_start, p_start + p_count)`.
 *
 * @note Zero heap allocations in the inner loop. Safe to invoke concurrently across worker threads
 *       provided `p_out_velocities` does not alias `p_velocities` and `p_grid` is immutable.
 */
IDEAM_RUNTIME_SIM_API void step_crowd_steering_range(
    const glm::vec3 *p_positions,
    const glm::vec3 *p_velocities,
    const glm::vec3 *p_preferred_velocities,
    const float *p_radii,
    const float *p_max_speeds,
    const uint32_t *p_flags,
    uint32_t p_total_agents,
    const CrowdSpatialGrid &p_grid,
    const CrowdSteeringParamsPOD &p_params,
    const glm::vec2 *p_optional_flow_vectors,
    const FlowFieldGridDescPOD *p_optional_flow_desc,
    const float *p_optional_influence,
    const InfluenceMapDescPOD *p_optional_influence_desc,
    glm::vec3 *p_out_velocities,
    size_t p_start,
    size_t p_count
) noexcept;

/**
 * @brief Thread-safe range kernel integrating agent positions (`pos += vel * dt`).
 */
IDEAM_RUNTIME_SIM_API void integrate_nav_agents_range(
    glm::vec3 *p_positions,
    const glm::vec3 *p_velocities,
    float p_dt,
    size_t p_start,
    size_t p_count
) noexcept;

} // namespace ideam::core::navigation
