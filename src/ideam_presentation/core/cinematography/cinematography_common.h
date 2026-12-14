#pragma once

/**
 * @file cinematography_common.h
 * @brief Pure C++26 DOD PODs, enums, and inline transform/frustum/XR math helpers
 *        for `IdeamCinematography` (`ideam_presentation`).
 *
 * Strictly pure C++26 with zero `godot_cpp` includes so `pure_core_env` compiles cleanly.
 *
 * @note Alignment & Layout: All hot PODs are `alignas(64)` with exact cache-line sizes
 *       verified via `static_assert(std::is_trivially_copyable_v<...>)` and `sizeof` checks.
 * @note Thread-safety: Inline value helpers are stateless and thread-safe.
 */

#include "core/utilities/seed_stream.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace ideam::core {

inline constexpr float kCinematographyPi     = 3.14159265358979323846f;
inline constexpr float kCinematographyDeg2Rad = kCinematographyPi / 180.0f;
inline constexpr float kCinematographyRad2Deg = 180.0f / kCinematographyPi;

/**
 * @brief Coordinate space evaluation mode for `ShadowNode3D` and `LayeredCameraRig3D`.
 */
enum class ShadowSpaceMode : uint8_t {
    GLOBAL          = 0, ///< Sample source global transform, apply scalar/offset, write target global transform.
    LOCAL           = 1, ///< Sample source local transform, apply scalar/offset, write target local transform.
    ANCHOR_RELATIVE = 2, ///< Express source relative to `source_anchor`, apply scalar/offset, project into `target_anchor`.
    PORTAL_RELATIVE = 3  ///< `ANCHOR_RELATIVE` with 180-degree Y portal inversion between entry & exit anchors.
};

/**
 * @brief Order in which multiplicative scalars and additive offsets are applied.
 */
enum class ShadowApplyOrder : uint8_t {
    SCALE_THEN_OFFSET = 0, ///< `result = value * scalar + offset` (default).
    OFFSET_THEN_SCALE = 1  ///< `result = (value + offset) * scalar`.
};

/**
 * @brief Transform tracking source mode for `ShadowNode3D` in monoscopic vs. XR scenes.
 */
enum class XREyeTrackMode : uint8_t {
    NODE_POSE   = 0, ///< Read the tracked `Node3D` transform directly.
    CENTER_HEAD = 1, ///< Read `XRCamera3D` / averaged XR head pose when OpenXR is active.
    LEFT_EYE    = 2, ///< Read XR view 0 (left eye) pose via `XRInterface::get_transform_for_view`.
    RIGHT_EYE   = 3  ///< Read XR view 1 (right eye) pose via `XRInterface::get_transform_for_view`.
};

/**
 * @brief Preconfigured layered-rendering role for `LayeredCameraRig3D`.
 */
enum class LayeredCameraRole : uint8_t {
    PORTAL            = 0, ///< Exit-anchor portal rendering with optional 180-deg flip & clip plane.
    SKYBOX_3D         = 1, ///< Valve-style miniature 3D skybox (`position_scalar < 1`, rotation 1:1).
    VIEWMODEL_OVERLAY = 2, ///< Dedicated foreground/weapon overlay camera with isolated cull mask.
    PIP_MONITOR       = 3, ///< Picture-in-picture security/mirror monitor camera.
    CUSTOM            = 4  ///< User-defined multi-camera layered setup.
};

/**
 * @brief XR stereo camera management policy for `LayeredCameraRig3D`.
 */
enum class XRStereoMode : uint8_t {
    AUTO_DETECT_XR       = 0, ///< Automatically switch between 1 mono camera and 2 XR eye cameras.
    FORCE_MONO           = 1, ///< Always render a single monoscopic camera even when XR is active.
    FORCE_DUAL_EYE_STEREO = 2 ///< Always maintain and sync left/right eye cameras & viewports.
};

/**
 * @brief How interpupillary distance (IPD) eye separation scales when shadowing an XR viewer.
 */
enum class XRIPDScaleMode : uint8_t {
    MATCH_POSITION_SCALAR = 0, ///< Scale eye separation by `position_scalar` (ideal for miniature 3D skyboxes).
    UNITY_WORLD_SCALE     = 1, ///< Preserve 1:1 physical IPD eye offset around scaled head center (ideal for portals).
    CUSTOM_IPD_SCALE      = 2  ///< Scale eye separation around head center by `custom_ipd_scale`.
};

/**
 * @brief Driving behavior for a virtual `CameraRig3D`.
 */
enum class CameraRigMode : uint8_t {
    STATIC            = 0, ///< Uses the `CameraRig3D` node's own transform.
    FOLLOW_LOOK_AT    = 1, ///< Damped follow behind/offset from target with optional look-at aiming.
    SPLINE_RAIL       = 2, ///< Evaluates `Spline3DResource` or `SplineNode3D` with optional Bishop frames.
    ORBIT             = 3, ///< Spherical yaw/pitch/radius orbit around `follow_target`.
    XR_COMFORT_ANCHOR = 4  ///< Horizon-locked comfort anchor designed to drive an `XROrigin3D`.
};

/**
 * @brief Motion-sickness mitigation policy when driving an XR rig (`XROrigin3D` / `XRCamera3D`).
 */
enum class XRComfortMode : uint8_t {
    FULL_6DOF                    = 0, ///< Unconstrained 6DoF pose (use with caution in VR).
    HORIZON_LOCKED_NO_ROLL       = 1, ///< Preserves yaw only or zeroes roll; keeps horizon level.
    TRANSLATION_ONLY_NO_PITCH_ROLL = 2, ///< Preserves yaw and translation; strips pitch & roll + shake.
    SNAP_CUT_ONLY                = 3  ///< Teleports only on discrete rig transitions; suppresses continuous rotation.
};

/**
 * @brief Parametric easing mode used by `DataOrientedCinematography` rig transitions.
 */
enum class CameraBlendEase : uint8_t {
    LINEAR      = 0,
    SMOOTHSTEP  = 1,
    CUBIC_IN_OUT = 2,
    EXPONENTIAL = 3
};

/**
 * @brief Comparison modes for `DirectionalQueryLogic` (1:1 parity with legacy directional query).
 */
enum class DirectionalComparison : uint8_t {
    WITHIN_ANGLE        = 0,
    OUTSIDE_ANGLE       = 1,
    FACING_EACH_OTHER   = 2,
    PERPENDICULAR       = 3,
    COLLINEAR_ALIGNMENT = 4
};

namespace shadow_sync_flags {
inline constexpr uint32_t ENABLED         = 1u << 0;
inline constexpr uint32_t POSITION        = 1u << 1;
inline constexpr uint32_t ROTATION        = 1u << 2;
inline constexpr uint32_t SCALE           = 1u << 3;
inline constexpr uint32_t PORTAL_FLIP_180 = 1u << 4;
inline constexpr uint32_t HAS_PREVIOUS    = 1u << 5;
} // namespace shadow_sync_flags

namespace camera_lens_sync_flags {
inline constexpr uint32_t PROJECTION  = 1u << 0;
inline constexpr uint32_t FOV_SIZE    = 1u << 1;
inline constexpr uint32_t CLIP_PLANES = 1u << 2;
inline constexpr uint32_t CULL_MASK   = 1u << 3;
inline constexpr uint32_t OFFSETS     = 1u << 4;
inline constexpr uint32_t ENVIRONMENT = 1u << 5;
inline constexpr uint32_t ATTRIBUTES  = 1u << 6;
inline constexpr uint32_t COMPOSITOR  = 1u << 7;
inline constexpr uint32_t XR_STEREO   = 1u << 8;
inline constexpr uint32_t ALL         = 0x1FFu;
} // namespace camera_lens_sync_flags

namespace camera_rig_flags {
inline constexpr uint32_t ACTIVE            = 1u << 0;
inline constexpr uint32_t XR_ACTIVE         = 1u << 1;
inline constexpr uint32_t USE_BISHOP_FRAMES = 1u << 2;
inline constexpr uint32_t AUTO_PROJECT_RAIL = 1u << 3;
inline constexpr uint32_t ENABLE_SHAKE      = 1u << 4;
} // namespace camera_rig_flags

/**
 * @brief Sampled source transform input for DOD shadow evaluation (64 bytes, `alignas(64)`).
 */
struct alignas(64) ShadowTransformInputPOD {
    float position[3]        = {0.0f, 0.0f, 0.0f};               // 12B
    float head_center_pos[3] = {0.0f, 0.0f, 0.0f};               // 12B -> 24B (XR IPD anchor)
    float rotation_xyzw[4]   = {0.0f, 0.0f, 0.0f, 1.0f};         // 16B -> 40B
    float scale[3]           = {1.0f, 1.0f, 1.0f};               // 12B -> 52B
    uint32_t flags           = shadow_sync_flags::ENABLED;       // 4B  -> 56B
    uint32_t owner_slot      = 0u;                               // 4B  -> 60B
    uint8_t eye_index        = 0u;                               // 1B
    uint8_t has_head_center  = 0u;                               // 1B
    uint8_t reserved[2]      = {0u, 0u};                         // 2B  -> 64B
};

static_assert(sizeof(ShadowTransformInputPOD) == 64, "ShadowTransformInputPOD must be 64 bytes.");
static_assert(alignof(ShadowTransformInputPOD) == 64, "ShadowTransformInputPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<ShadowTransformInputPOD>, "ShadowTransformInputPOD must be trivially copyable.");

/**
 * @brief Shadow transform configuration including multiplicative scalars, additive offsets,
 *        coordinate anchors, damping, and XR IPD scaling (192 bytes, `alignas(64)`).
 */
struct alignas(64) ShadowTransformConfigPOD {
    // Cache line 0 (0..64)
    float position_scalar[3]     = {1.0f, 1.0f, 1.0f};           // 12B
    float damping_speed          = 0.0f;                         // 4B -> 16B
    float position_offset[3]     = {0.0f, 0.0f, 0.0f};           // 12B
    float custom_ipd_scale       = 1.0f;                         // 4B -> 32B
    float rotation_scalar[3]     = {1.0f, 1.0f, 1.0f};           // 12B
    uint32_t sync_flags          = shadow_sync_flags::ENABLED | shadow_sync_flags::POSITION | shadow_sync_flags::ROTATION | shadow_sync_flags::SCALE; // 4B -> 48B
    float rotation_offset_rad[3] = {0.0f, 0.0f, 0.0f};           // 12B
    float portal_clip_bias       = 0.02f;                        // 4B -> 64B

    // Cache line 1 (64..128)
    float scale_scalar[3]        = {1.0f, 1.0f, 1.0f};           // 12B
    uint8_t space_mode           = static_cast<uint8_t>(ShadowSpaceMode::GLOBAL); // 1B
    uint8_t apply_order          = static_cast<uint8_t>(ShadowApplyOrder::SCALE_THEN_OFFSET); // 1B
    uint8_t ipd_scale_mode       = static_cast<uint8_t>(XRIPDScaleMode::MATCH_POSITION_SCALAR); // 1B
    uint8_t eye_mode             = static_cast<uint8_t>(XREyeTrackMode::NODE_POSE); // 1B -> 80B
    float scale_offset[3]        = {0.0f, 0.0f, 0.0f};           // 12B
    uint32_t reserved0           = 0u;                           // 4B -> 96B
    float source_anchor_pos[3]   = {0.0f, 0.0f, 0.0f};           // 12B
    float reserved1              = 0.0f;                         // 4B -> 112B
    float source_anchor_quat[4]  = {0.0f, 0.0f, 0.0f, 1.0f};     // 16B -> 128B

    // Cache line 2 (128..192)
    float target_anchor_pos[3]   = {0.0f, 0.0f, 0.0f};           // 12B
    float reserved2              = 0.0f;                         // 4B -> 144B
    float target_anchor_quat[4]  = {0.0f, 0.0f, 0.0f, 1.0f};     // 16B -> 160B
    float source_anchor_scale[3] = {1.0f, 1.0f, 1.0f};           // 12B
    float reserved3              = 0.0f;                         // 4B -> 176B
    float target_anchor_scale[3] = {1.0f, 1.0f, 1.0f};           // 12B
    float reserved4              = 0.0f;                         // 4B -> 192B
};

static_assert(sizeof(ShadowTransformConfigPOD) == 192, "ShadowTransformConfigPOD must be 192 bytes.");
static_assert(alignof(ShadowTransformConfigPOD) == 64, "ShadowTransformConfigPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<ShadowTransformConfigPOD>, "ShadowTransformConfigPOD must be trivially copyable.");

/**
 * @brief Evaluated output transform from DOD shadow processing (64 bytes, `alignas(64)`).
 */
struct alignas(64) ShadowTransformOutputPOD {
    float position[3]      = {0.0f, 0.0f, 0.0f};                 // 12B
    float delta_applied    = 0.0f;                               // 4B -> 16B
    float rotation_xyzw[4] = {0.0f, 0.0f, 0.0f, 1.0f};           // 16B -> 32B
    float scale[3]         = {1.0f, 1.0f, 1.0f};                 // 12B -> 44B
    uint32_t dirty         = 0u;                                 // 4B -> 48B
    uint32_t owner_slot    = 0u;                                 // 4B -> 52B
    uint32_t flags         = 0u;                                 // 4B -> 56B
    uint8_t eye_index      = 0u;                                 // 1B
    uint8_t reserved[7]    = {0u, 0u, 0u, 0u, 0u, 0u, 0u};       // 7B -> 64B
};

static_assert(sizeof(ShadowTransformOutputPOD) == 64, "ShadowTransformOutputPOD must be 64 bytes.");
static_assert(alignof(ShadowTransformOutputPOD) == 64, "ShadowTransformOutputPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<ShadowTransformOutputPOD>, "ShadowTransformOutputPOD must be trivially copyable.");

/**
 * @brief Asymmetric frustum bounds extracted from an XR eye projection matrix (64 bytes, `alignas(64)`).
 */
struct alignas(64) AsymmetricFrustumParamsPOD {
    float left         = -0.05f;
    float right        = 0.05f;
    float bottom       = -0.05f;
    float top          = 0.05f;
    float near_plane   = 0.05f;
    float far_plane    = 4000.0f;
    float frustum_size = 0.1f;
    float offset_x     = 0.0f;
    float offset_y     = 0.0f;
    float aspect       = 1.0f;
    uint32_t valid     = 0u;
    uint32_t reserved[5] = {0u, 0u, 0u, 0u, 0u};
};

static_assert(sizeof(AsymmetricFrustumParamsPOD) == 64, "AsymmetricFrustumParamsPOD must be 64 bytes.");
static_assert(alignof(AsymmetricFrustumParamsPOD) == 64, "AsymmetricFrustumParamsPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<AsymmetricFrustumParamsPOD>, "AsymmetricFrustumParamsPOD must be trivially copyable.");

/**
 * @brief SoA 6-plane frustum representation for L1-cached point & sphere culling (128 bytes, `alignas(64)`).
 */
struct alignas(64) CameraFrustumPOD {
    float plane_nx[6]  = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};  // 24B
    float plane_ny[6]  = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};  // 24B -> 48B
    float plane_nz[6]  = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};  // 24B -> 72B
    float plane_d[6]   = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};  // 24B -> 96B
    float origin[3]    = {0.0f, 0.0f, 0.0f};                      // 12B
    float near_plane   = 0.05f;                                   // 4B  -> 112B
    float forward[3]   = {0.0f, 0.0f, -1.0f};                     // 12B
    float far_plane    = 4000.0f;                                 // 4B  -> 128B
};

static_assert(sizeof(CameraFrustumPOD) == 128, "CameraFrustumPOD must be 128 bytes.");
static_assert(alignof(CameraFrustumPOD) == 64, "CameraFrustumPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<CameraFrustumPOD>, "CameraFrustumPOD must be trivially copyable.");

/**
 * @brief Virtual camera rig snapshot fed into priority-weighted DOD rig blending (64 bytes, `alignas(64)`).
 */
struct alignas(64) CameraRigStatePOD {
    float position[3]      = {0.0f, 0.0f, 0.0f};                  // 12B
    float fov_deg          = 75.0f;                               // 4B  -> 16B
    float rotation_xyzw[4] = {0.0f, 0.0f, 0.0f, 1.0f};            // 16B -> 32B
    float near_plane       = 0.05f;                               // 4B
    float far_plane        = 4000.0f;                             // 4B
    float weight           = 1.0f;                                // 4B
    float shake_trauma     = 0.0f;                                // 4B  -> 48B
    int32_t priority       = 0;                                   // 4B
    uint32_t flags         = camera_rig_flags::ACTIVE;            // 4B
    uint32_t shake_seed_lo = 1337u;                               // 4B
    uint8_t comfort_mode   = static_cast<uint8_t>(XRComfortMode::HORIZON_LOCKED_NO_ROLL); // 1B
    uint8_t rig_mode       = static_cast<uint8_t>(CameraRigMode::STATIC);                 // 1B
    uint8_t reserved[2]    = {0u, 0u};                            // 2B  -> 64B
};

static_assert(sizeof(CameraRigStatePOD) == 64, "CameraRigStatePOD must be 64 bytes.");
static_assert(alignof(CameraRigStatePOD) == 64, "CameraRigStatePOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<CameraRigStatePOD>, "CameraRigStatePOD must be trivially copyable.");

/**
 * @brief Aggregated runtime telemetry reported by `CinematographyDOD` (64 bytes, `alignas(64)`).
 */
struct alignas(64) CinematographyTelemetryPOD {
    uint32_t registered_shadow_nodes = 0u;
    uint32_t synced_shadow_nodes     = 0u;
    uint32_t registered_layered_rigs = 0u;
    uint32_t synced_stereo_eyes      = 0u;
    uint32_t registered_camera_rigs  = 0u;
    uint32_t active_camera_rigs      = 0u;
    uint32_t xr_stereo_active        = 0u;
    uint32_t xr_view_count           = 1u;
    int32_t active_rig_priority      = 0;
    float dominant_fov_deg           = 75.0f;
    uint32_t frame_counter           = 0u;
    uint32_t reserved[5]             = {0u, 0u, 0u, 0u, 0u};
};

static_assert(sizeof(CinematographyTelemetryPOD) == 64, "CinematographyTelemetryPOD must be 64 bytes.");
static_assert(alignof(CinematographyTelemetryPOD) == 64, "CinematographyTelemetryPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<CinematographyTelemetryPOD>, "CinematographyTelemetryPOD must be trivially copyable.");

namespace cinematography {

/** @brief Normalizes a quaternion `(x, y, z, w)` in-place; falls back to identity if near-zero. */
inline void quat_normalize(float q[4]) noexcept {
    const float len_sq = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    if (len_sq <= 1e-12f) {
        q[0] = 0.0f;
        q[1] = 0.0f;
        q[2] = 0.0f;
        q[3] = 1.0f;
        return;
    }
    const float inv_len = 1.0f / std::sqrt(len_sq);
    q[0] *= inv_len;
    q[1] *= inv_len;
    q[2] *= inv_len;
    q[3] *= inv_len;
}

/** @brief Computes the conjugate of a unit quaternion `(x, y, z, w)`. */
inline void quat_conj(const float q[4], float r_out[4]) noexcept {
    r_out[0] = -q[0];
    r_out[1] = -q[1];
    r_out[2] = -q[2];
    r_out[3] =  q[3];
}

/** @brief Multiplies `a * b` in `(x, y, z, w)` Hamilton order. */
inline void quat_mul(const float a[4], const float b[4], float r_out[4]) noexcept {
    const float x = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    const float y = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    const float z = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    const float w = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    r_out[0] = x;
    r_out[1] = y;
    r_out[2] = z;
    r_out[3] = w;
}

/** @brief Rotates 3D vector `v` by unit quaternion `q = (x, y, z, w)`. */
inline void quat_rotate_vec3(const float q[4], const float v[3], float r_out[3]) noexcept {
    const float tx = 2.0f * (q[1] * v[2] - q[2] * v[1]);
    const float ty = 2.0f * (q[2] * v[0] - q[0] * v[2]);
    const float tz = 2.0f * (q[0] * v[1] - q[1] * v[0]);

    const float cx = q[1] * tz - q[2] * ty;
    const float cy = q[2] * tx - q[0] * tz;
    const float cz = q[0] * ty - q[1] * tx;

    r_out[0] = v[0] + q[3] * tx + cx;
    r_out[1] = v[1] + q[3] * ty + cy;
    r_out[2] = v[2] + q[3] * tz + cz;
}

/** @brief Shortest-arc normalized linear interpolation between unit quaternions `a` and `b`. */
inline void quat_nlerp_shortest(const float a[4], const float b[4], float t, float r_out[4]) noexcept {
    const float tc = std::clamp(t, 0.0f, 1.0f);
    const float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    const float sign = (dot < 0.0f) ? -1.0f : 1.0f;
    const float omt = 1.0f - tc;
    r_out[0] = omt * a[0] + tc * sign * b[0];
    r_out[1] = omt * a[1] + tc * sign * b[1];
    r_out[2] = omt * a[2] + tc * sign * b[2];
    r_out[3] = omt * a[3] + tc * sign * b[3];
    quat_normalize(r_out);
}

/** @brief Builds quaternion `(x, y, z, w)` from Euler angles in Godot's `EULER_ORDER_YXZ` (`pitch, yaw, roll`). */
inline void quat_from_euler_yxz(float p_pitch_x, float p_yaw_y, float p_roll_z, float r_out[4]) noexcept {
    const float hx = p_pitch_x * 0.5f;
    const float hy = p_yaw_y * 0.5f;
    const float hz = p_roll_z * 0.5f;

    const float sx = std::sin(hx), cx = std::cos(hx);
    const float sy = std::sin(hy), cy = std::cos(hy);
    const float sz = std::sin(hz), cz = std::cos(hz);

    // q = q_y * q_x * q_z
    r_out[0] = cy * sx * cz + sy * cx * sz;
    r_out[1] = sy * cx * cz - cy * sx * sz;
    r_out[2] = cy * cx * sz - sy * sx * cz;
    r_out[3] = cy * cx * cz + sy * sx * sz;
    quat_normalize(r_out);
}

/** @brief Extracts Euler angles `(pitch_x, yaw_y, roll_z)` matching Godot's `EULER_ORDER_YXZ`. */
inline void euler_yxz_from_quat(const float q_in[4], float &r_pitch_x, float &r_yaw_y, float &r_roll_z) noexcept {
    float q[4] = {q_in[0], q_in[1], q_in[2], q_in[3]};
    quat_normalize(q);

    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float m00 = 1.0f - 2.0f * (y * y + z * z);
    const float m02 = 2.0f * (x * z + y * w);
    const float m10 = 2.0f * (x * y + z * w);
    const float m11 = 1.0f - 2.0f * (x * x + z * z);
    const float m12 = 2.0f * (y * z - x * w);
    const float m20 = 2.0f * (x * z - y * w);
    const float m22 = 1.0f - 2.0f * (x * x + y * y);

    const float sin_x = std::clamp(-m12, -1.0f, 1.0f);
    r_pitch_x = std::asin(sin_x);

    if (std::abs(m12) < 0.999999f) {
        r_yaw_y  = std::atan2(m02, m22);
        r_roll_z = std::atan2(m10, m11);
    } else {
        r_yaw_y  = std::atan2(-m20, m00);
        r_roll_z = 0.0f;
    }
}

/** @brief Constrains a rotation quaternion according to `XRComfortMode` for VR comfort. */
inline void quat_apply_xr_comfort(float q[4], XRComfortMode p_mode) noexcept {
    if (p_mode == XRComfortMode::FULL_6DOF) {
        quat_normalize(q);
        return;
    }
    if (p_mode == XRComfortMode::SNAP_CUT_ONLY) {
        q[0] = 0.0f;
        q[1] = 0.0f;
        q[2] = 0.0f;
        q[3] = 1.0f;
        return;
    }
    float pitch = 0.0f, yaw = 0.0f, roll = 0.0f;
    euler_yxz_from_quat(q, pitch, yaw, roll);
    if (p_mode == XRComfortMode::HORIZON_LOCKED_NO_ROLL) {
        quat_from_euler_yxz(pitch, yaw, 0.0f, q);
    } else if (p_mode == XRComfortMode::TRANSLATION_ONLY_NO_PITCH_ROLL) {
        quat_from_euler_yxz(0.0f, yaw, 0.0f, q);
    }
}

/** @brief Evaluates parametric camera blend easing in `[0, 1]`. */
[[nodiscard]] inline float eval_camera_ease(float p_t, CameraBlendEase p_ease) noexcept {
    const float t = std::clamp(p_t, 0.0f, 1.0f);
    switch (p_ease) {
        case CameraBlendEase::SMOOTHSTEP:
            return t * t * (3.0f - 2.0f * t);
        case CameraBlendEase::CUBIC_IN_OUT:
            return (t < 0.5f) ? (4.0f * t * t * t) : (1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) * 0.5f);
        case CameraBlendEase::EXPONENTIAL:
            return (t >= 1.0f) ? 1.0f : (1.0f - std::pow(2.0f, -10.0f * t));
        case CameraBlendEase::LINEAR:
        default:
            return t;
    }
}

/**
 * @brief Evaluates whether point `(px, py, pz)` with optional sphere radius `p_radius`
 *        intersects the outward-normal frustum `p_frustum` (`n . p - d <= radius` for all planes).
 */
[[nodiscard]] inline bool frustum_intersects_sphere(
    const CameraFrustumPOD &p_frustum,
    float px,
    float py,
    float pz,
    float p_radius = 0.0f,
    uint32_t p_num_planes = 6u
) noexcept {
    const uint32_t count = std::min<uint32_t>(p_num_planes, 6u);
    for (uint32_t i = 0u; i < count; ++i) {
        const float dist =
            p_frustum.plane_nx[i] * px +
            p_frustum.plane_ny[i] * py +
            p_frustum.plane_nz[i] * pz -
            p_frustum.plane_d[i];
        if (dist > p_radius) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Computes deterministic multi-axis camera shake offsets from `SeedStreamPOD` trauma^2.
 */
inline void compute_camera_shake_offset(
    uint32_t p_seed_lo,
    float p_time_sec,
    float p_trauma,
    float r_pos_offset[3],
    float r_rot_offset_rad[3]
) noexcept {
    const float clamped = std::clamp(p_trauma, 0.0f, 1.0f);
    const float shake = clamped * clamped;
    if (shake <= 1e-5f) {
        r_pos_offset[0] = r_pos_offset[1] = r_pos_offset[2] = 0.0f;
        r_rot_offset_rad[0] = r_rot_offset_rad[1] = r_rot_offset_rad[2] = 0.0f;
        return;
    }

    const float t = p_time_sec * 18.0f;
    const int64_t step0 = static_cast<int64_t>(std::floor(t));
    const float frac = t - static_cast<float>(step0);
    const float s = frac * frac * (3.0f - 2.0f * frac);

    auto sample_axis = [&](uint64_t p_channel) -> float {
        const uint64_t base = (static_cast<uint64_t>(p_seed_lo) << 16) ^ (p_channel * 0x9E3779B97F4A7C15ULL);
        SeedStreamPOD s0(base + static_cast<uint64_t>(step0));
        SeedStreamPOD s1(base + static_cast<uint64_t>(step0 + 1));
        const float v0 = s0.next_unit_float() * 2.0f - 1.0f;
        const float v1 = s1.next_unit_float() * 2.0f - 1.0f;
        return v0 + (v1 - v0) * s;
    };

    r_pos_offset[0] = sample_axis(1u) * shake * 0.12f;
    r_pos_offset[1] = sample_axis(2u) * shake * 0.12f;
    r_pos_offset[2] = sample_axis(3u) * shake * 0.06f;

    constexpr float kMaxAngleRad = 3.5f * kCinematographyDeg2Rad;
    r_rot_offset_rad[0] = sample_axis(4u) * shake * kMaxAngleRad;
    r_rot_offset_rad[1] = sample_axis(5u) * shake * kMaxAngleRad;
    r_rot_offset_rad[2] = sample_axis(6u) * shake * kMaxAngleRad * 1.3f;
}

} // namespace cinematography
} // namespace ideam::core
