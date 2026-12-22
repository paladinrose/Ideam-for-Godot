#pragma once

/**
 * @file compute_task_registration.h
 * @brief Registers the Tier 0 `"Compute"` GPU bridge domain pack in `IdeamTaskRegistry`.
 *
 * Exposes `RDStorageBufferSyncTransformLogic`, `RDTexture2DRDBridgeTransformLogic`,
 * `RDStd140Std430LayoutPackTransformLogic`, `RDPushConstantPackTransformLogic`, and
 * `RDComputePipelineDispatchTransformLogic` so `TaskGraphDOD` and downstream packs can
 * synchronize SSBOs, `Texture2DRD`/`Texture3DRD` atlases, and compute dispatches uniformly.
 */

namespace ideam::godot_ext {

/**
 * @brief Registers the `"Compute"` domain pack and runtime factories with `IdeamTaskRegistry`.
 */
void register_compute_task_domain();

/**
 * @brief Detaches the `"Compute"` domain pack prior to module teardown.
 */
void unregister_compute_task_domain();

} // namespace ideam::godot_ext
