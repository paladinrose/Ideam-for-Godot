#pragma once

/**
 * @file materials_common.h
 * @brief Pure C++26 DOD PODs, enums, and inline blend/hash helpers for `IdeamMaterials` (`ideam_presentation`).
 *
 * Strictly pure C++26 with zero `godot_cpp` includes so `pure_core_env` compiles cleanly.
 *
 * @note Alignment & Layout: Hot PODs are `alignas(64)` and exactly 64 bytes, verified via
 *       `static_assert(std::is_trivially_copyable_v<...>)` and `sizeof` checks.
 * @note Thread-safety: Inline value helpers are stateless and thread-safe.
 */

#include "core/utilities/seed_stream.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief Conflict-resolution mode when multiple `MaterialEffectResource`s target the same channel.
 */
enum class MaterialBlendMode : uint8_t {
    PRIORITY         = 0, ///< Highest-priority active effect wins.
    ADD              = 1, ///< Sum active contributions onto the base value (or direct sum).
    AVERAGE          = 2, ///< Arithmetic mean across all active contributors.
    PRIORITY_AVERAGE = 3  ///< Priority-weighted mean across active contributors.
};

/**
 * @brief Target material/rendering mechanism driven by `MaterialFX` or DOD sync tasks.
 */
enum class MaterialTargetKind : uint8_t {
    SHADER_MATERIAL      = 0, ///< `ShaderMaterial` parameter (`material_set_param`).
    STANDARD_MATERIAL_3D = 1, ///< `StandardMaterial3D` `BaseMaterial3D` property.
    ORM_MATERIAL_3D      = 2, ///< `ORMMaterial3D` `BaseMaterial3D` property.
    INSTANCE_UNIFORM     = 3  ///< Per-instance uniform (`instance_geometry_set_shader_parameter`).
};

/**
 * @brief Value kind carried by a `MaterialEffectSamplePOD` / `MaterialResolvedChannelPOD`.
 */
enum class MaterialChannelValueKind : uint8_t {
    FLOAT   = 0,
    COLOR   = 1,
    BOOL    = 2,
    TEXTURE = 3
};

/**
 * @brief Parametric easing curve applied to normalized `[0, 1]` tween progress.
 */
enum class MaterialTrackEaseMode : uint8_t {
    LINEAR      = 0,
    SMOOTHSTEP  = 1,
    EASE_IN     = 2,
    EASE_OUT    = 3,
    EASE_IN_OUT = 4
};

/**
 * @brief Canonical PBR texture slot classification shared between `Materializer` and `IdeamImages`.
 */
enum class PbrMapSlot : uint8_t {
    ALBEDO            = 0,
    NORMAL            = 1,
    HEIGHT            = 2,
    ROUGHNESS         = 3,
    METALLIC          = 4,
    SPECULAR          = 5,
    AMBIENT_OCCLUSION = 6,
    ORM               = 7,
    EMISSION          = 8,
    REFRACTION        = 9,
    MASK              = 10,
    COUNT             = 11
};

/**
 * @brief Shader uniform value type descriptor used by DOD uniform-sync task logics.
 */
enum class ShaderUniformValueType : uint8_t {
    FLOAT32 = 0,
    INT32   = 1,
    VECTOR2 = 2,
    VECTOR3 = 3,
    VECTOR4 = 4,
    COLOR   = 5
};

/**
 * @brief Reduction mode for `GlobalShaderParameterSyncTransformLogic`.
 */
enum class ShaderReductionMode : uint8_t {
    SINGLE_ELEMENT = 0,
    AVERAGE        = 1,
    SUM            = 2,
    MAX_VALUE      = 3
};

namespace material_track_flags {
inline constexpr uint32_t ACTIVE    = 1u << 0;
inline constexpr uint32_t TWEENING  = 1u << 1;
inline constexpr uint32_t LOOP      = 1u << 2;
inline constexpr uint32_t PING_PONG = 1u << 3;
inline constexpr uint32_t DIRTY     = 1u << 4;
inline constexpr uint32_t REVERSE   = 1u << 5;
} // namespace material_track_flags

/**
 * @brief Contiguous DOD tween/state track for one active `MaterialEffectResource` instance (64 bytes).
 */
struct alignas(64) MaterialEffectTrackPOD {
    uint32_t track_id                 = 0u;                           // 4B
    uint32_t effect_index             = 0u;                           // 4B
    int32_t priority                  = 0;                            // 4B
    int32_t base_priority             = 0;                            // 4B
    uint32_t flags                    = material_track_flags::ACTIVE; // 4B
    MaterialTrackEaseMode ease_mode   = MaterialTrackEaseMode::LINEAR;// 1B
    uint8_t reserved_a[3]             = {0, 0, 0};                    // 3B -> 24B
    float current_value               = 0.0f;                         // 4B
    float start_value                 = 0.0f;                         // 4B
    float target_value                = 0.0f;                         // 4B
    float default_value               = 0.0f;                         // 4B
    float elapsed_time                = 0.0f;                         // 4B
    float duration                    = 0.1f;                         // 4B -> 48B
    uint8_t reserved_padding[16]      = {0};                          // 16B -> 64B
};

static_assert(sizeof(MaterialEffectTrackPOD) == 64, "MaterialEffectTrackPOD must be 64 bytes.");
static_assert(alignof(MaterialEffectTrackPOD) == 64, "MaterialEffectTrackPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<MaterialEffectTrackPOD>, "MaterialEffectTrackPOD must be trivially copyable.");

/**
 * @brief Single sampled channel contribution emitted by an effect track (64 bytes).
 */
struct alignas(64) MaterialEffectSamplePOD {
    uint64_t channel_hash                = 0ULL;                           // 8B
    uint32_t track_id                    = 0u;                             // 4B
    int32_t priority                     = 0;                              // 4B
    MaterialChannelValueKind value_kind  = MaterialChannelValueKind::FLOAT;// 1B
    MaterialBlendMode blend_mode         = MaterialBlendMode::PRIORITY;    // 1B
    uint8_t bool_value                   = 0u;                             // 1B
    uint8_t active                       = 1u;                             // 1B
    float float_value                    = 0.0f;                           // 4B -> 24B
    float color_rgba[4]                  = {1.0f, 1.0f, 1.0f, 1.0f};       // 16B -> 40B
    float weight                         = 1.0f;                           // 4B
    uint32_t texture_index               = 0u;                             // 4B -> 48B
    uint8_t reserved_padding[16]         = {0};                            // 16B -> 64B
};

static_assert(sizeof(MaterialEffectSamplePOD) == 64, "MaterialEffectSamplePOD must be 64 bytes.");
static_assert(alignof(MaterialEffectSamplePOD) == 64, "MaterialEffectSamplePOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<MaterialEffectSamplePOD>, "MaterialEffectSamplePOD must be trivially copyable.");

/**
 * @brief Resolved target parameter state after blending active effect samples (64 bytes).
 */
struct alignas(64) MaterialResolvedChannelPOD {
    uint64_t channel_hash                = 0ULL;                           // 8B
    MaterialChannelValueKind value_kind  = MaterialChannelValueKind::FLOAT;// 1B
    MaterialBlendMode blend_mode         = MaterialBlendMode::PRIORITY;    // 1B
    uint8_t dirty                        = 0u;                             // 1B
    uint8_t has_override                 = 0u;                             // 1B
    uint8_t resolved_bool                = 0u;                             // 1B
    uint8_t base_bool                    = 0u;                             // 1B
    uint16_t contributor_count           = 0u;                             // 2B -> 16B
    int32_t winning_priority             = 0;                              // 4B
    float resolved_float                 = 0.0f;                           // 4B
    float base_float                     = 0.0f;                           // 4B
    uint32_t resolved_texture_index      = 0u;                             // 4B -> 32B
    float resolved_rgba[4]               = {1.0f, 1.0f, 1.0f, 1.0f};       // 16B -> 48B
    float base_rgba[4]                   = {1.0f, 1.0f, 1.0f, 1.0f};       // 16B -> 64B
};

static_assert(sizeof(MaterialResolvedChannelPOD) == 64, "MaterialResolvedChannelPOD must be 64 bytes.");
static_assert(alignof(MaterialResolvedChannelPOD) == 64, "MaterialResolvedChannelPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<MaterialResolvedChannelPOD>, "MaterialResolvedChannelPOD must be trivially copyable.");

/**
 * @brief Draw-call / MultiMesh material variant sort key and bucket descriptor (64 bytes).
 */
struct alignas(64) MaterialVariantKeyPOD {
    uint64_t sort_key                = 0ULL; // 8B
    uint64_t instance_rid_raw        = 0ULL; // 8B
    uint64_t material_rid_raw        = 0ULL; // 8B
    uint32_t material_id             = 0u;   // 4B
    uint32_t shader_permutation_mask = 0u;   // 4B
    uint32_t group_mask              = 0u;   // 4B
    int32_t bucket_id                = 0;    // 4B
    uint8_t lod_level                = 0u;   // 1B
    uint8_t target_kind              = 0u;   // 1B
    uint8_t reserved_padding[22]     = {0};  // 22B -> 64B
};

static_assert(sizeof(MaterialVariantKeyPOD) == 64, "MaterialVariantKeyPOD must be 64 bytes.");
static_assert(alignof(MaterialVariantKeyPOD) == 64, "MaterialVariantKeyPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<MaterialVariantKeyPOD>, "MaterialVariantKeyPOD must be trivially copyable.");

/**
 * @brief Coarse frame telemetry counters for `MaterialsDOD` and `DataOrientedMaterials` (64 bytes).
 */
struct alignas(64) MaterialBatchTelemetryPOD {
    uint32_t active_track_count       = 0u;   // 4B
    uint32_t completed_track_count    = 0u;   // 4B
    uint32_t resolved_channel_count   = 0u;   // 4B
    uint32_t dirty_channel_count      = 0u;   // 4B
    uint32_t rid_sync_count           = 0u;   // 4B
    uint32_t materialized_asset_count = 0u;   // 4B
    uint32_t packed_orm_count         = 0u;   // 4B
    uint32_t frame_counter            = 0u;   // 4B
    uint64_t total_steps              = 0ULL; // 8B -> 40B
    uint8_t reserved_padding[24]      = {0};  // 24B -> 64B
};

static_assert(sizeof(MaterialBatchTelemetryPOD) == 64, "MaterialBatchTelemetryPOD must be 64 bytes.");
static_assert(alignof(MaterialBatchTelemetryPOD) == 64, "MaterialBatchTelemetryPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<MaterialBatchTelemetryPOD>, "MaterialBatchTelemetryPOD must be trivially copyable.");

// ============================================================================
// Inline Pure-C++26 Helpers
// ============================================================================

/**
 * @brief Computes deterministic 64-bit FNV-1a hash for a material/shader parameter name.
 */
[[nodiscard]] constexpr uint64_t fnv1a_64_material_channel(std::string_view p_name) noexcept {
    uint64_t h = 14695981039346656037ULL;
    for (const char ch : p_name) {
        h ^= static_cast<uint64_t>(static_cast<uint8_t>(ch));
        h *= 1099511628211ULL;
    }
    return h;
}

/**
 * @brief Evaluates parametric easing for normalized progress `p_t` clamped to `[0.0f, 1.0f]`.
 */
[[nodiscard]] inline float evaluate_track_ease(float p_t, MaterialTrackEaseMode p_mode) noexcept {
    const float t = std::clamp(p_t, 0.0f, 1.0f);
    switch (p_mode) {
        case MaterialTrackEaseMode::SMOOTHSTEP:
            return t * t * (3.0f - 2.0f * t);
        case MaterialTrackEaseMode::EASE_IN:
            return t * t;
        case MaterialTrackEaseMode::EASE_OUT: {
            const float inv = 1.0f - t;
            return 1.0f - inv * inv;
        }
        case MaterialTrackEaseMode::EASE_IN_OUT:
            return (t < 0.5f) ? (2.0f * t * t) : (1.0f - std::pow(-2.0f * t + 2.0f, 2.0f) * 0.5f);
        case MaterialTrackEaseMode::LINEAR:
        default:
            return t;
    }
}

/**
 * @brief Packs `(material_id, group_mask, lod_level)` into a deterministic sort key or modulo bucket
 *        using Tier 0 `SeedStreamPOD`.
 */
[[nodiscard]] inline int64_t compute_variant_sort_key(
    uint32_t p_material_id,
    uint32_t p_group_mask,
    uint8_t p_lod_level,
    int32_t p_num_buckets
) noexcept {
    const uint64_t packed = (static_cast<uint64_t>(p_material_id) << 32) |
                            (static_cast<uint64_t>(p_group_mask & 0x00FFFFFFu) << 8) |
                            static_cast<uint64_t>(p_lod_level);
    if (p_num_buckets > 0) {
        SeedStreamPOD stream(packed != 0ULL ? packed : SeedStreamPOD::kDefaultSeed);
        return static_cast<int64_t>(stream.next_u64() % static_cast<uint64_t>(p_num_buckets));
    }
    return static_cast<int64_t>(packed);
}

} // namespace ideam::core
