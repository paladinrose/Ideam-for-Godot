#pragma once

/**
 * @file vr_locomotion_interface.h
 * @brief Neutral Tier 0 VR locomotion profile POD and service interface decoupling `ideam_foundation` from `games`.
 *
 * Higher-tier packs (e.g., `ideam_runtime_sim`'s `GameplayControlMap` in D2.2) can register an
 * `IVRLocomotionProfileProvider` under `VR_LOCOMOTION_SERVICE_ID` via `ToolRegistry::register_service()`
 * so `IdeamVRSpatialRig3D` consumes locomotion settings with zero upward DLL dependencies.
 *
 * @note Thread-safety: `VRLocomotionProfilePOD` is trivially copyable. Service lookups on
 *       `ToolRegistry` must run on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/resource.hpp>

#include <cstdint>
#include <type_traits>

namespace ideam::godot_ext {

/** @brief `ToolRegistry` service identifier used by packs supplying VR locomotion profiles. */
inline constexpr const char *VR_LOCOMOTION_SERVICE_ID = "vr.locomotion_profile";

/**
 * @brief Cache-aligned POD carrying VR rig locomotion parameters resolved from a control map.
 */
struct alignas(16) VRLocomotionProfilePOD {
    float fly_speed = 3.5f;              ///< Free-fly horizontal speed in meters/second.
    float vertical_speed = 2.5f;         ///< Vertical elevation speed in meters/second.
    float snap_turn_degrees = 30.0f;     ///< Discrete yaw snap-turn increment in degrees.
    float smooth_turn_speed_deg = 90.0f; ///< Continuous smooth yaw turn rate in degrees/second.
    uint8_t use_snap_turn = 1u;          ///< Non-zero for snap turn, zero for smooth turn.
    uint8_t right_hand_dominant = 1u;    ///< Non-zero for right-hand dominance, zero for left-hand.
    uint8_t reserved_[14] = {};          ///< Explicit padding to 32 bytes.
};

static_assert(std::is_trivially_copyable_v<VRLocomotionProfilePOD>, "VRLocomotionProfilePOD must be trivially copyable.");
static_assert(sizeof(VRLocomotionProfilePOD) == 32, "VRLocomotionProfilePOD must remain 32 bytes.");
static_assert(alignof(VRLocomotionProfilePOD) == 16, "VRLocomotionProfilePOD must be 16-byte aligned.");

/**
 * @brief Abstract provider interface registered via `ToolRegistry` (`ToolServiceHook::service_ptr`)
 *        to translate domain-specific control maps into `VRLocomotionProfilePOD`.
 */
class IDEAM_FOUNDATION_API IVRLocomotionProfileProvider {
public:
    virtual ~IVRLocomotionProfileProvider() = default;

    /**
     * @brief Extracts VR locomotion settings from `p_control_map` into `r_out_profile`.
     * @param p_control_map Source control-map resource (may be `nullptr`).
     * @param r_out_profile Destination locomotion profile populated on success.
     * @return `true` if `p_control_map` was recognized and `r_out_profile` was populated.
     */
    [[nodiscard]] virtual bool resolve_locomotion_profile(
        const godot::Resource *p_control_map,
        VRLocomotionProfilePOD &r_out_profile
    ) const = 0;
};

} // namespace ideam::godot_ext
