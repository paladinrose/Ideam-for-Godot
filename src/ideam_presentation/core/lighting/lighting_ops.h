#pragma once

/**
 * @file lighting_ops.h
 * @brief Coarse `IDEAM_PRESENTATION_API` pure C++26 DOD batch kernels for `IdeamLighting`.
 *
 * Compiled under `pure_core_env` with zero `godot_cpp` dependencies.
 *
 * @note Thread-safety: Stateless batch functions operating solely on caller-owned POD arrays.
 */

#include "export.h"
#include "core/lighting/lighting_common.h"

#include <cstddef>
#include <cstdint>

namespace ideam::core::lighting {

/**
 * @brief Advances all enabled `LightModulatorPOD` tracks by `p_delta` seconds.
 * @param p_mods Contiguous array of light modulators.
 * @param p_count Number of elements in `p_mods`.
 * @param p_delta Frame delta time in seconds (clamped `>= 0.0f`).
 * @param r_energy_mults Optional per-modulator output energy multipliers (`p_count` floats).
 * @param r_color_offsets_rgb3 Optional per-modulator RGB jitter offsets (`p_count * 3` floats).
 * @param r_pos_offsets_xyz3 Optional per-modulator XYZ position offsets (`p_count * 3` floats).
 * @return Number of modulators whose output changed or ticked this step.
 */
IDEAM_PRESENTATION_API uint32_t step_light_modulators_batch(
    LightModulatorPOD *p_mods,
    size_t p_count,
    float p_delta,
    float *r_energy_mults = nullptr,
    float *r_color_offsets_rgb3 = nullptr,
    float *r_pos_offsets_xyz3 = nullptr
) noexcept;

/**
 * @brief Evaluates perceptual light importance, distance fade, spatial clustering, and shadow-caster budgets.
 * @param p_lights Input contiguous array of `LightInstancePOD`.
 * @param p_count Number of lights in `p_lights` and `r_results`.
 * @param p_config Viewer/camera and budget limits.
 * @param p_opt_mods Optional array of `LightModulatorPOD` indexed via `LightModulatorPOD::light_index` or slot.
 * @param p_mod_count Number of modulators in `p_opt_mods`.
 * @param r_results Output array of `LightBudgetResultPOD` (`prev_shadow_enabled` is read for hysteresis).
 * @param r_opt_telemetry Optional output telemetry summary populated for this batch.
 */
IDEAM_PRESENTATION_API void evaluate_light_importance_budget_batch(
    const LightInstancePOD *p_lights,
    size_t p_count,
    const LightBudgetConfigPOD &p_config,
    const LightModulatorPOD *p_opt_mods,
    size_t p_mod_count,
    LightBudgetResultPOD *r_results,
    LightingBatchTelemetryPOD *r_opt_telemetry = nullptr
) noexcept;

/**
 * @brief Compacts visible budgeted lights into 64-byte `std430`-aligned GPU records (`LightGpuStd430POD`).
 * @return Number of visible lights packed into `r_out_gpu` (`<= p_max_gpu_lights`).
 */
IDEAM_PRESENTATION_API uint32_t pack_lights_std430_batch(
    const LightInstancePOD *p_lights,
    const LightBudgetResultPOD *p_results,
    size_t p_count,
    LightGpuStd430POD *r_out_gpu,
    size_t p_max_gpu_lights
) noexcept;

/**
 * @brief Projects active `DIRECTIONAL`, `OMNI`, and `SPOT` lights into L2 Spherical Harmonics probes.
 */
IDEAM_PRESENTATION_API void project_lights_to_sh_probes_batch(
    const LightInstancePOD *p_lights,
    const LightBudgetResultPOD *p_opt_results,
    size_t p_light_count,
    LightProbeSHPOD *r_probes,
    size_t p_probe_count,
    const float p_ambient_rgb[3]
) noexcept;

/**
 * @brief Samples radius-weighted L2 SH irradiance at `p_query_count` world positions and normals.
 */
IDEAM_PRESENTATION_API void sample_sh_probes_irradiance_batch(
    const LightProbeSHPOD *p_probes,
    size_t p_probe_count,
    const float *p_positions_xyz,
    const float *p_normals_xyz,
    size_t p_query_count,
    float *r_out_rgb3
) noexcept;

} // namespace ideam::core::lighting
