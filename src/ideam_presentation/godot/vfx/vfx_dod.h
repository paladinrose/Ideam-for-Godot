#pragma once

/**
 * @file vfx_dod.h
 * @brief Coarse `IDEAM_PRESENTATION_API` DOD coordinator bridging `DataOrientedVFX`,
 *        `VfxParticleEmitter3D`, `VfxFieldVolume3D`, and `VfxTrailRibbon3D` with
 *        pure-core `vfx_ops`.
 *
 * @note Thread-safety: Mutating contiguous SoA particle/field/ribbon buffers and running
 *       batch steps must occur on the Godot main thread.
 */

#include "export.h"
#include "core/vfx/vfx_common.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Contiguous SoA CPU particle pool owned per emitter or batch slot.
 */
struct IDEAM_PRESENTATION_API VfxParticlePoolDOD {
    std::vector<uint8_t> alive_flags;
    std::vector<float> pos_xyz3;
    std::vector<float> vel_xyz3;
    std::vector<float> age_life_xy2;
    std::vector<float> scale;
    std::vector<float> color_rgba4;
    uint32_t spawn_cursor = 0u;
    uint32_t active_count = 0u;

    void resize(size_t p_capacity);
    void clear() noexcept;
};

/**
 * @brief Non-`GDCLASS` DOD state coordinator driving particle pools, 3D curl/vortex fields,
 *        trail ribbon buffers, and `IdeamVFX` telemetry.
 */
class IDEAM_PRESENTATION_API VfxDOD {
private:
    std::vector<float> scratch_verts_xyz3_;
    std::vector<float> scratch_uvs_xy2_;
    core::VfxBatchTelemetryPOD telemetry_{};

public:
    VfxDOD() = default;
    ~VfxDOD() = default;

    VfxDOD(const VfxDOD &) = delete;
    VfxDOD &operator=(const VfxDOD &) = delete;

    /** @brief Clears scratch geometry buffers and telemetry counters. */
    void clear() noexcept;

    /** @brief Steps one SoA `VfxParticlePoolDOD` against `p_cfg` and optional 3D field. */
    void step_particle_pool(
        VfxParticlePoolDOD &r_pool,
        const core::VfxEmitterConfigPOD &p_cfg,
        float p_delta,
        uint32_t p_spawn_budget,
        const float *p_opt_field_xyz3,
        const core::VfxFieldGridDescPOD *p_opt_field_desc,
        uint32_t &r_out_spawned,
        uint32_t &r_out_expired
    ) noexcept;

    /** @brief Rebuilds a 3D velocity field grid (`p_desc.grid_x * grid_y * grid_z * 3` floats). */
    void rebuild_field_grid(
        const core::VfxFieldGridDescPOD &p_desc,
        const float *p_opt_potential_xyz3,
        std::vector<float> &r_out_vel_xyz3
    ) const;

    /** @brief Generates triangle-list ribbon vertices/UVs in internal scratch arrays and returns vertex count. */
    uint32_t build_trail_ribbon_scratch(
        const core::VfxRibbonConfigPOD &p_cfg,
        const float *p_history_xyz3,
        size_t p_history_point_count
    );

    [[nodiscard]] const std::vector<float> &scratch_verts_xyz3() const noexcept { return scratch_verts_xyz3_; }
    [[nodiscard]] const std::vector<float> &scratch_uvs_xy2() const noexcept { return scratch_uvs_xy2_; }

    /** @brief Mutable access to `VfxBatchTelemetryPOD`. */
    [[nodiscard]] core::VfxBatchTelemetryPOD &telemetry_mut() noexcept { return telemetry_; }
    /** @brief Read-only access to `VfxBatchTelemetryPOD`. */
    [[nodiscard]] const core::VfxBatchTelemetryPOD &get_telemetry() const noexcept { return telemetry_; }
};

} // namespace ideam::godot_ext
