#pragma once

/**
 * @file materials_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamMaterials` (`ideam_presentation`).
 *
 * Registers the `"IdeamMaterials"` `TaskDomainPack` (4 Transform, 1 Query, 1 Metadata = 6 DOD
 * shader parameter sync, data texture pack, epsilon dirty culling, and variant bucketing tasks)
 * with `IdeamTaskRegistry` at scene init and detaches factories cleanly on unload.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *MATERIALS_TASK_DOMAIN_NAME   = "IdeamMaterials";
inline constexpr const char *MATERIALS_TASK_MANIFEST_PATH = "res://addons/ideam_presentation/resources/materials_task_manifest.tres";
inline constexpr int MATERIALS_TASK_MANIFEST_VERSION      = 1;

enum class MaterialsTransformLogicId : uint32_t {
    GLOBAL_SHADER_PARAM_SYNC   = 0,
    INSTANCE_SHADER_PARAM_SYNC = 1,
    SHADER_MATERIAL_PARAM_SYNC = 2,
    SHADER_DATA_TEXTURE_PACK   = 3,
    COUNT                      = 4
};

enum class MaterialsQueryLogicId : uint32_t {
    SHADER_PARAM_EPSILON_DIRTY = 0,
    COUNT                      = 1
};

enum class MaterialsMetadataLogicId : uint32_t {
    MATERIAL_VARIANT_BUCKET = 0,
    COUNT                   = 1
};

void register_materials_task_domain();
void unregister_materials_task_domain();

} // namespace ideam::godot_ext
