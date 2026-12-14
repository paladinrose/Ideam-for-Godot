#pragma once

/**
 * @file lighting_dod.h
 * @brief Coarse `IDEAM_PRESENTATION_API` DOD coordinator bridging `DataOrientedLighting` /
 *        `LightSource3D` / `LightProbeGrid3D` with pure-core `lighting_ops` and optional
 *        `RenderingDevice` `std430` storage buffers.
 *
 * @note Thread-safety: Mutating contiguous POD vectors, stepping budgets, and syncing
 *       `RenderingDevice` buffers must occur on the Godot main thread.
 */

#include "export.h"
#include "core/lighting/lighting_common.h"

#include <godot_cpp/variant/rid.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Non-`GDCLASS` DOD state coordinator driving batched light modulation, budgeting,
 *        `std430` SSBO packing, and L2 Spherical Harmonics GI probes.
 */
class IDEAM_PRESENTATION_API LightingDOD {
private:
    std::vector<core::LightInstancePOD> lights_;
    std::vector<core::LightModulatorPOD> modulators_;
    std::vector<core::LightBudgetResultPOD> results_;
    std::vector<core::LightGpuStd430POD> gpu_lights_;
    std::vector<core::LightProbeSHPOD> probes_;
    core::LightingBatchTelemetryPOD telemetry_{};

    godot::RID gpu_ssbo_rid_;
    uint32_t gpu_ssbo_capacity_bytes_ = 0u;
    uint32_t packed_gpu_light_count_  = 0u;

public:
    LightingDOD() = default;
    ~LightingDOD();

    LightingDOD(const LightingDOD &) = delete;
    LightingDOD &operator=(const LightingDOD &) = delete;

    /** @brief Clears all light/modulator/probe buffers, telemetry, and owned `RenderingDevice` SSBOs. */
    void clear();

    /** @brief Resizes contiguous light and budget-result arrays (preserving existing `prev_shadow_enabled` where valid). */
    void resize_lights(size_t p_count);

    /** @brief Direct mutable access to `LightInstancePOD` staging storage. */
    [[nodiscard]] std::vector<core::LightInstancePOD> &lights() noexcept { return lights_; }
    [[nodiscard]] const std::vector<core::LightInstancePOD> &lights() const noexcept { return lights_; }

    /** @brief Direct mutable access to `LightModulatorPOD` tracks. */
    [[nodiscard]] std::vector<core::LightModulatorPOD> &modulators() noexcept { return modulators_; }
    [[nodiscard]] const std::vector<core::LightModulatorPOD> &modulators() const noexcept { return modulators_; }

    /** @brief Direct mutable access to `LightBudgetResultPOD` output array. */
    [[nodiscard]] std::vector<core::LightBudgetResultPOD> &results() noexcept { return results_; }
    [[nodiscard]] const std::vector<core::LightBudgetResultPOD> &results() const noexcept { return results_; }

    /** @brief Direct mutable access to packed `LightGpuStd430POD` records. */
    [[nodiscard]] std::vector<core::LightGpuStd430POD> &gpu_lights() noexcept { return gpu_lights_; }
    [[nodiscard]] const std::vector<core::LightGpuStd430POD> &gpu_lights() const noexcept { return gpu_lights_; }

    /** @brief Direct mutable access to `LightProbeSHPOD` L2 SH probes. */
    [[nodiscard]] std::vector<core::LightProbeSHPOD> &probes() noexcept { return probes_; }
    [[nodiscard]] const std::vector<core::LightProbeSHPOD> &probes() const noexcept { return probes_; }

    /** @brief Advances modulators and evaluates perceptual light & shadow budgets for `p_delta` seconds. */
    void step_and_budget(float p_delta, const core::LightBudgetConfigPOD &p_config);

    /** @brief Compacts visible lights into `gpu_lights_` up to `p_max_lights` and returns packed count. */
    uint32_t pack_gpu_lights(uint32_t p_max_lights = 0u);

    /** @brief Uploads `gpu_lights_` into an owned `RenderingDevice` storage buffer when `rd != nullptr`. */
    bool sync_gpu_light_ssbo();

    /** @brief Returns the `RenderingDevice` SSBO RID holding `LightGpuStd430POD` records (invalid if unsynced/headless). */
    [[nodiscard]] godot::RID get_gpu_light_ssbo_rid() const noexcept { return gpu_ssbo_rid_; }

    /** @brief Returns the number of visible lights packed in the most recent GPU pack step. */
    [[nodiscard]] uint32_t get_packed_gpu_light_count() const noexcept { return packed_gpu_light_count_; }

    /** @brief Frees any `RenderingDevice` resources owned by this `LightingDOD` instance. */
    void release_gpu_resources() noexcept;

    /** @brief Projects active `lights_` (and `results_`) into `probes_` with `p_ambient_rgb`. */
    void bake_sh_probes(const float p_ambient_rgb[3]);

    /** @brief Samples radius-weighted L2 SH irradiance across `probes_` for `p_query_count` queries. */
    void sample_sh_irradiance(
        const float *p_positions_xyz,
        const float *p_normals_xyz,
        size_t p_query_count,
        float *r_out_rgb3
    ) const;

    /** @brief Increments `dirty_rid_writes` telemetry counter. */
    void record_rid_writes(uint32_t p_write_count) noexcept;

    /** @brief Updates reported probe count in telemetry. */
    void set_probe_count_telemetry(uint32_t p_probe_count) noexcept;

    /** @brief Returns the latest `LightingBatchTelemetryPOD` snapshot. */
    [[nodiscard]] const core::LightingBatchTelemetryPOD &get_telemetry() const noexcept { return telemetry_; }
};

} // namespace ideam::godot_ext
