#pragma once

/**
 * @file cymatics_solver_core.h
 * @brief Pure C++26 acoustic wave, Chladni/Bessel modal field, nodal particle drift,
 *        mesh resonance displacement, directional sector reduction, and shadow-zone classifier
 *        (`src/ideam_worldgen/core/cymatics/`).
 */

#include "export.h"
#include "core/cymatics/cymatics_common.h"

#include <cstdint>

namespace ideam::core {

/**
 * @brief Stateless pure C++26 solver kernels for FDTD acoustics, modal fields, and directional reduction.
 */
class IDEAM_WORLDGEN_API CymaticsSolverCore {
public:
    // --- CYM1: 2D / 3D FDTD Acoustic Wave Propagation ---

    /**
     * @brief Advances a 2D finite-difference acoustic pressure grid by one timestep.
     * @param p_prev Pressure field at `t - dt`.
     * @param p_curr Pressure field at `t`.
     * @param p_next Output pressure field at `t + dt`.
     * @param p_reflectivity Optional obstacle reflectivity mask in `[0, 1]` (may be `nullptr`).
     * @param p_cfg Grid dimensions, CFL wave parameters, and damping configuration.
     */
    static void step_fdtd_2d(
        const float *p_prev,
        const float *p_curr,
        float *p_next,
        const float *p_reflectivity,
        const CymaticGridConfigPOD &p_cfg
    ) noexcept;

    /**
     * @brief Advances a 3D finite-difference acoustic pressure volume by one timestep.
     * @note Falls back to `step_fdtd_2d()` when `p_cfg.depth <= 1`.
     */
    static void step_fdtd_3d(
        const float *p_prev,
        const float *p_curr,
        float *p_next,
        const float *p_reflectivity,
        const CymaticGridConfigPOD &p_cfg
    ) noexcept;

    // --- CYM2: Chladni Plate & Circular Bessel Modal Field ---

    /** @brief Evaluates Bessel function of the first kind `J_order(p_x)` via deterministic series. */
    [[nodiscard]] static float bessel_j(int p_order, float p_x) noexcept;

    /**
     * @brief Evaluates superposed Chladni rectangular and/or Bessel circular eigenmodes over a 2D grid.
     * @param p_out_field Output scalar modal amplitude grid (`width * height`).
     * @param p_cfg Grid and modal harmonic parameters.
     * @param p_fft_peaks Optional harmonic gain array (up to 4 harmonics used; may be `nullptr`).
     * @param p_fft_count Number of elements in `p_fft_peaks`.
     * @param p_time_sec Simulation clock in seconds for standing-wave phase modulation.
     */
    static void evaluate_chladni_modal_field(
        float *p_out_field,
        const CymaticGridConfigPOD &p_cfg,
        const float *p_fft_peaks = nullptr,
        uint32_t p_fft_count     = 0u,
        float p_time_sec         = 0.0f
    ) noexcept;

    // --- CYM3: Stochastic Gradient Nodal Drift ---

    /**
     * @brief Advects 2D particles down the squared-amplitude gradient toward cymatic nodal lines.
     */
    static void advect_particles_nodal_drift(
        float *p_pos_x,
        float *p_pos_y,
        uint32_t p_particle_count,
        const float *p_field,
        const CymaticGridConfigPOD &p_cfg,
        float p_drift_strength,
        float p_jitter_amplitude,
        uint32_t p_seed
    ) noexcept;

    // --- CYM4: 3D Mesh Resonance Displacement ---

    /**
     * @brief Displaces 3D mesh vertices along normals using sampled cymatic field amplitude.
     */
    static void displace_mesh_resonance(
        float *p_verts_xyz,
        const float *p_normals_xyz,
        uint32_t p_vertex_count,
        const float *p_field,
        const CymaticGridConfigPOD &p_cfg,
        float p_displacement_scale,
        float *p_out_nodal_intensity = nullptr
    ) noexcept;

    // --- CYM5: Listener Directional Sector Reduction ---

    /**
     * @brief Reduces 2D acoustic energy around a listener position into `p_sector_count` polar bins.
     */
    static void reduce_directional_sectors(
        const float *p_field,
        const CymaticGridConfigPOD &p_cfg,
        float p_listener_grid_x,
        float p_listener_grid_y,
        float p_reference_yaw_rad,
        CymaticSectorPOD *p_out_sectors,
        uint32_t p_sector_count
    ) noexcept;

    // --- CYM6: Acoustic Shadow Zone Classification (0=LOS, 1=Diffracted, 2=Reverberant, 3=Shadow) ---

    /**
     * @brief Classifies each grid cell into `AcousticShadowClass` via DDA occlusion marching.
     */
    static void classify_shadow_zones(
        const float *p_field,
        const float *p_reflectivity,
        uint8_t *p_out_lod_classes,
        const CymaticGridConfigPOD &p_cfg,
        float p_source_grid_x,
        float p_source_grid_y
    ) noexcept;
};

} // namespace ideam::core
