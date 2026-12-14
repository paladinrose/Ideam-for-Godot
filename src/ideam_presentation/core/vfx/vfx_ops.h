#pragma once

/**
 * @file vfx_ops.h
 * @brief Coarse `IDEAM_PRESENTATION_API` pure C++26 DOD batch kernels for `IdeamVFX`.
 *
 * Compiled under `pure_core_env` with zero `godot_cpp` dependencies.
 *
 * @note Thread-safety: Stateless batch kernels operating solely on caller-owned POD/SoA buffers.
 */

#include "export.h"
#include "core/vfx/vfx_common.h"

#include <cstddef>
#include <cstdint>

namespace ideam::core::vfx {

/**
 * @brief Steps an SoA CPU particle pool: spawns up to `p_spawn_budget` inactive slots,
 *        integrates velocity/gravity/drag and optional 3D vector field advection, advances
 *        lifetimes, evaluates scale/color curves, and expires dead particles.
 */
IDEAM_PRESENTATION_API void step_particle_pool_batch(
    const VfxEmitterConfigPOD &p_cfg,
    float p_delta,
    uint32_t p_spawn_budget,
    uint32_t &r_spawn_cursor,
    size_t p_capacity,
    uint8_t *r_alive_flags,
    float *r_pos_xyz3,
    float *r_vel_xyz3,
    float *r_age_life_xy2,
    float *r_scale,
    float *r_color_rgba4,
    const float *p_opt_field_xyz3,
    const VfxFieldGridDescPOD *p_opt_field_desc,
    uint32_t &r_out_active_count,
    uint32_t &r_out_spawned,
    uint32_t &r_out_expired
) noexcept;

/**
 * @brief Generates a 3D velocity vector field (`CURL_NOISE`, `VORTEX_SWIRL`,
 *        `RADIAL_ATTRACTOR`, or `DIRECTIONAL_WIND`) into `r_out_vel_xyz3`.
 */
IDEAM_PRESENTATION_API void generate_curl_noise_field_batch(
    const VfxFieldGridDescPOD &p_desc,
    const float *p_opt_potential_xyz3,
    float *r_out_vel_xyz3
) noexcept;

/**
 * @brief Scatters particle positions into a 3D voxel scalar density grid via trilinear P2G splatting.
 */
IDEAM_PRESENTATION_API void splat_particles_to_density_grid_batch(
    const VfxFieldGridDescPOD &p_desc,
    const float *p_positions_xyz3,
    const float *p_opt_weights,
    size_t p_particle_count,
    float p_splat_weight,
    float *r_density_grid
) noexcept;

/**
 * @brief Generates triangle-list billboarded or velocity/world-up trail ribbon geometry
 *        from contiguous trail history chains (`num_trails * history_steps` `xyz3` points).
 * @return Number of vertices emitted into `r_out_verts_xyz3` (always a multiple of 6).
 */
IDEAM_PRESENTATION_API uint32_t generate_trail_ribbons_batch(
    const VfxRibbonConfigPOD &p_cfg,
    const float *p_history_xyz3,
    size_t p_history_point_count,
    float *r_out_verts_xyz3,
    float *r_out_uvs_xy2,
    size_t p_max_vertices
) noexcept;

/**
 * @brief Solves one explicit damped manifold wave PDE step across indexed surface vertices.
 */
IDEAM_PRESENTATION_API void step_surface_wave_pde_batch(
    size_t p_vert_count,
    const int32_t *p_indices,
    size_t p_index_count,
    float p_delta,
    float p_wave_speed,
    float p_wave_damping,
    float p_displacement_scale,
    float *r_verts_xyz3,
    const float *p_normals_xyz3,
    float *r_height_vel_xy2,
    float *p_scratch_lap_deg_2n
) noexcept;

/**
 * @brief Solves one explicit surface thermal diffusion and ablation recession step.
 */
IDEAM_PRESENTATION_API void step_surface_heat_ablation_batch(
    size_t p_vert_count,
    const int32_t *p_indices,
    size_t p_index_count,
    float p_delta,
    float p_thermal_diffusivity,
    float p_ambient_temp,
    float p_cooling_rate,
    float p_melting_temp,
    float p_ablation_rate,
    float p_viscous_sag_rate,
    float *r_verts_xyz3,
    const float *p_normals_xyz3,
    float *r_temperature,
    float *p_scratch_lap_deg_2n
) noexcept;

} // namespace ideam::core::vfx
