#pragma once

/**
 * @file animation_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamAnimation` (`ideam_spatial`).
 *
 * Registers the `"IdeamAnimation"` `TaskDomainPack` (9 Transform, 1 Metadata, 0 Query = 10 DOD
 * animation/IK/skinning/constraint tasks) with `IdeamTaskRegistry` at scene init and cleanly
 * detaches factories prior to module unload.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *ANIMATION_TASK_DOMAIN_NAME   = "IdeamAnimation";
inline constexpr const char *ANIMATION_TASK_MANIFEST_PATH = "res://addons/ideam_spatial/resources/animation_task_manifest.tres";
inline constexpr int ANIMATION_TASK_MANIFEST_VERSION      = 1;

/**
 * @brief Stable logic IDs for `IdeamAnimation` Transform tasks.
 */
enum class AnimationTransformLogicId : uint32_t {
    BLEND_SHAPE_EVALUATE             = 0,
    CPU_LINEAR_BLEND_SKINNING        = 1,
    FABRIK_CHAIN_IK                  = 2,
    FORWARD_KINEMATICS_CHAIN         = 3,
    OMNI_ROTATION_CONSTRAINT         = 4,
    PHYSICAL_ANIMATOR_PD_SYNCHRONIZER = 5,
    SKELETON_POSE_BRIDGE             = 6,
    SPRING_BONE_CHAIN                = 7,
    TWO_BONE_IK                      = 8,
    COUNT                            = 9
};

/**
 * @brief Stable logic IDs for `IdeamAnimation` Metadata tasks.
 */
enum class AnimationMetadataLogicId : uint32_t {
    BONE_INFLUENCE_GROUP_MASK = 0,
    COUNT                     = 1
};

/**
 * @brief Registers the `"IdeamAnimation"` domain pack, UI generators, and runtime task factories.
 */
void register_animation_task_domain();

/**
 * @brief Unregisters `"IdeamAnimation"` callbacks from `ideam::core::IdeamTaskRegistry`.
 */
void unregister_animation_task_domain();

} // namespace ideam::godot_ext
