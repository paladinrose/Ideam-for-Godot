#pragma once

/**
 * @file lighting_common.h
 * @brief Pure C++26 DOD PODs, enums, and inline lighting/GI/SH helpers for `IdeamLighting` (`ideam_presentation`).
 *
 * Strictly pure C++26 with zero `godot_cpp` includes so `pure_core_env` compiles cleanly.
 *
 * @note Alignment & Layout: Hot PODs are `alignas(64)` with exact 64B or 128B sizes verified
 *       via `static_assert(std::is_trivially_copyable_v<...>)` and `sizeof` checks.
 *       `LightGpuStd430POD` satisfies `ideam::core::compute::kGpuStd430Alignment` (16B) and
 *       64-byte cache-line alignment for zero-overhead `RenderingDevice` SSBO transfers.
 * @note Thread-safety: Inline value helpers are stateless and thread-safe.
 */

#include "core/compute/compute_common.h"
#include "core/utilities/seed_stream.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

inline constexpr float kLightingPi = 3.14159265358979323846f;

/**
 * @brief Supported 3D light emission topology matching Godot's `Light3D` subclasses.
 */
enum class LightKind : uint8_t {
    OMNI        = 0, ///< Omnidirectional point light (`OmniLight3D`).
    SPOT        = 1, ///< Cone-bounded spot light (`SpotLight3D`).
    DIRECTIONAL = 2  ///< Infinite parallel directional light (`DirectionalLight3D`).
};

/**
 * @brief Procedural modulation waveform evaluated by `step_light_modulators_batch`.
 */
enum class LightFlickerPattern : uint8_t {
    STEADY      = 0, ///< Constant unit multiplier (`1.0f`).
    FLICKER     = 1, ///< Randomized segment targets interpolated or stepped across `[min_duration, max_duration]`.
    CANDLE      = 2, ///< Warm dual-frequency organic oscillation with subtle stochastic jitter.
    FLUORESCENT = 3, ///< High steady output punctuated by brief probabilistic dips.
    PULSE       = 4, ///< Smooth sinusoidal oscillation between `energy_min` and `energy_max`.
    STROBE      = 5, ///< Crisp square-wave alternation between `energy_max` and `energy_min`.
    SPARK       = 6  ///< Brief high-energy arcs decaying exponentially toward `energy_min`.
};

/**
 * @brief Per-light shadow budget participation rule evaluated by `evaluate_light_importance_budget_batch`.
 */
enum class LightShadowPolicy : uint8_t {
    AUTO_BUDGET = 0, ///< Competes for limited `max_shadow_casters` slots via importance + hysteresis.
    ALWAYS_ON   = 1, ///< Prioritized for shadow casting whenever visible and requested.
    ALWAYS_OFF  = 2  ///< Never consumes a shadow-caster budget slot.
};

/**
 * @brief Distance/importance LOD tier assigned by `evaluate_light_importance_budget_batch`.
 */
enum class LightImportanceTier : uint8_t {
    HERO   = 0, ///< Highest-importance tier (typically shadow-eligible).
    NEAR   = 1, ///< Full-contribution active tier.
    FAR    = 2, ///< Distance-faded active tier.
    CULLED = 3  ///< Beyond budget or below minimum importance threshold.
};

/**
 * @brief Parametric easing mode used by `LightmapSwapper` transitions.
 */
enum class LightmapTransitionEase : uint8_t {
    LINEAR      = 0,
    SMOOTHSTEP  = 1,
    EASE_IN     = 2,
    EASE_OUT    = 3,
    EASE_IN_OUT = 4
};

/**
 * @brief Execution mode for `LightProbeSHBakeTransformLogic`.
 */
enum class LightingProbeMode : uint8_t {
    BAKE_PROBES       = 0, ///< Project active dynamic lights into L2 Spherical Harmonics probes.
    SAMPLE_IRRADIANCE = 1  ///< Sample directional irradiance at query positions/normals.
};

namespace light_instance_flags {
inline constexpr uint32_t ENABLED               = 1u << 0;
inline constexpr uint32_t CAST_SHADOW_REQUESTED = 1u << 1;
inline constexpr uint32_t HAS_MODULATOR         = 1u << 2;
inline constexpr uint32_t USE_KELVIN            = 1u << 3;
inline constexpr uint32_t DIRTY                 = 1u << 4;
inline constexpr uint32_t HERO_PRIORITY         = 1u << 5;
} // namespace light_instance_flags

namespace light_modulator_flags {
inline constexpr uint32_t ENABLED          = 1u << 0;
inline constexpr uint32_t FLICKER_COLOR    = 1u << 1;
inline constexpr uint32_t FLICKER_POSITION = 1u << 2;
inline constexpr uint32_t SMOOTH_INTERP    = 1u << 3;
} // namespace light_modulator_flags

namespace light_sync_mask {
inline constexpr uint32_t ENERGY = 1u << 0;
inline constexpr uint32_t COLOR  = 1u << 1;
inline constexpr uint32_t SHADOW = 1u << 2;
inline constexpr uint32_t RANGE  = 1u << 3;
} // namespace light_sync_mask

/**
 * @brief Contiguous DOD description of one light emitter (64 bytes, `alignas(64)`).
 */
struct alignas(64) LightInstancePOD {
    float position[3]               = {0.0f, 0.0f, 0.0f};        // 12B
    float range                     = 10.0f;                     // 4B -> 16B
    float direction[3]              = {0.0f, -1.0f, 0.0f};       // 12B
    float spot_angle_cos            = 0.70710677f;               // 4B -> 32B
    float color_rgb[3]              = {1.0f, 1.0f, 1.0f};        // 12B
    float base_energy               = 1.0f;                      // 4B -> 48B
    float attenuation               = 1.0f;                      // 4B
    float priority                  = 1.0f;                      // 4B
    uint32_t flags                  = light_instance_flags::ENABLED; // 4B -> 60B
    uint16_t owner_slot             = 0u;                        // 2B
    LightKind kind                  = LightKind::OMNI;           // 1B
    LightShadowPolicy shadow_policy = LightShadowPolicy::AUTO_BUDGET; // 1B -> 64B
};

static_assert(sizeof(LightInstancePOD) == 64, "LightInstancePOD must be 64 bytes.");
static_assert(alignof(LightInstancePOD) == 64, "LightInstancePOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<LightInstancePOD>, "LightInstancePOD must be trivially copyable.");

/**
 * @brief Deterministic per-light flicker/pulse modulation track (64 bytes, `alignas(64)`).
 */
struct alignas(64) LightModulatorPOD {
    uint64_t seed_state             = SeedStreamPOD::kDefaultSeed; // 8B
    uint32_t light_index            = 0u;                          // 4B
    uint32_t flags                  = light_modulator_flags::ENABLED | light_modulator_flags::SMOOTH_INTERP; // 4B -> 16B
    float elapsed                   = 0.0f;                        // 4B
    float segment_duration          = 0.08f;                       // 4B
    float min_duration              = 0.02f;                       // 4B
    float max_duration              = 0.20f;                       // 4B -> 32B
    float energy_min                = 0.75f;                       // 4B
    float energy_max                = 1.15f;                       // 4B
    float from_energy               = 1.0f;                        // 4B
    float to_energy                 = 1.0f;                        // 4B -> 48B
    float current_energy            = 1.0f;                        // 4B
    float color_jitter_amp          = 0.05f;                       // 4B
    float position_jitter_amp       = 0.02f;                       // 4B -> 60B
    LightFlickerPattern pattern     = LightFlickerPattern::STEADY; // 1B
    uint8_t dirty                   = 0u;                          // 1B
    uint8_t reserved[2]             = {0u, 0u};                    // 2B -> 64B
};

static_assert(sizeof(LightModulatorPOD) == 64, "LightModulatorPOD must be 64 bytes.");
static_assert(alignof(LightModulatorPOD) == 64, "LightModulatorPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<LightModulatorPOD>, "LightModulatorPOD must be trivially copyable.");

/**
 * @brief Viewer/budget parameters passed to `evaluate_light_importance_budget_batch` (64 bytes, `alignas(64)`).
 */
struct alignas(64) LightBudgetConfigPOD {
    float viewer_position[3]        = {0.0f, 0.0f, 0.0f};  // 12B
    float fade_begin_distance       = 40.0f;               // 4B -> 16B
    float viewer_forward[3]         = {0.0f, 0.0f, -1.0f}; // 12B
    float fade_end_distance         = 100.0f;              // 4B -> 32B
    float shadow_hysteresis_margin  = 0.15f;               // 4B
    float min_importance_threshold  = 0.005f;              // 4B
    float view_cone_weight          = 0.35f;               // 4B
    float cluster_cell_size         = 8.0f;                // 4B -> 48B
    uint32_t max_active_lights      = 64u;                 // 4B
    uint32_t max_shadow_casters     = 8u;                  // 4B
    uint32_t num_cluster_buckets    = 64u;                 // 4B
    uint32_t flags                  = 0u;                  // 4B -> 64B
};

static_assert(sizeof(LightBudgetConfigPOD) == 64, "LightBudgetConfigPOD must be 64 bytes.");
static_assert(alignof(LightBudgetConfigPOD) == 64, "LightBudgetConfigPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<LightBudgetConfigPOD>, "LightBudgetConfigPOD must be trivially copyable.");

/**
 * @brief Per-light budgeted output record including hysteresis & cluster assignment (64 bytes, `alignas(64)`).
 */
struct alignas(64) LightBudgetResultPOD {
    uint64_t cluster_key            = 0ULL;                    // 8B
    uint32_t light_index            = 0u;                      // 4B
    float importance_score          = 0.0f;                    // 4B -> 16B
    float distance_sq               = 0.0f;                    // 4B
    float effective_energy          = 0.0f;                    // 4B -> 24B
    float effective_color_rgb[3]    = {1.0f, 1.0f, 1.0f};      // 12B -> 36B
    float position_offset[3]        = {0.0f, 0.0f, 0.0f};      // 12B -> 48B
    float fade_factor               = 1.0f;                    // 4B -> 52B
    uint8_t visible                 = 0u;                      // 1B
    uint8_t shadow_enabled          = 0u;                      // 1B
    uint8_t prev_shadow_enabled     = 0u;                      // 1B
    uint8_t lod_tier                = 0u;                      // 1B
    uint8_t dirty                   = 0u;                      // 1B
    uint8_t reserved[7]             = {0u};                    // 7B -> 64B
};

static_assert(sizeof(LightBudgetResultPOD) == 64, "LightBudgetResultPOD must be 64 bytes.");
static_assert(alignof(LightBudgetResultPOD) == 64, "LightBudgetResultPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<LightBudgetResultPOD>, "LightBudgetResultPOD must be trivially copyable.");

/**
 * @brief `std430`-compatible GPU light descriptor synced to `RenderingDevice` SSBOs (64 bytes, `alignas(64)`).
 *
 * Matches `struct GpuLight` in `addons/ideam_presentation/shaders/lighting/light_cluster_cull.glsl`.
 */
struct alignas(64) LightGpuStd430POD {
    float pos_range[4]     = {0.0f, 0.0f, 0.0f, 10.0f}; // xyz = position, w = range (16B)
    float color_energy[4]  = {1.0f, 1.0f, 1.0f, 1.0f};  // rgb = linear color, w = effective energy (16B)
    float dir_spot[4]      = {0.0f, -1.0f, 0.0f, 0.7f}; // xyz = direction, w = spot_angle_cos (16B)
    uint32_t meta_flags[4] = {0u, 0u, 0u, 0u};          // x=(kind|flags<<8), y=(lod|shadow<<8), z=cluster32, w=atten_bits (16B)
};

static_assert(sizeof(LightGpuStd430POD) == 64, "LightGpuStd430POD must be 64 bytes.");
static_assert(alignof(LightGpuStd430POD) == 64, "LightGpuStd430POD must be 64-byte aligned.");
static_assert(alignof(LightGpuStd430POD) >= compute::kGpuStd430Alignment, "LightGpuStd430POD must satisfy std430 alignment.");
static_assert(std::is_trivially_copyable_v<LightGpuStd430POD>, "LightGpuStd430POD must be trivially copyable.");

/**
 * @brief L2 Spherical Harmonics irradiance probe (9 RGB coefficients + sphere bounds, 128 bytes, `alignas(64)`).
 */
struct alignas(64) LightProbeSHPOD {
    float sh_r[9]     = {0.0f};                     // 36B
    float sh_g[9]     = {0.0f};                     // 36B -> 72B
    float sh_b[9]     = {0.0f};                     // 36B -> 108B
    float position[3] = {0.0f, 0.0f, 0.0f};         // 12B -> 120B
    float radius      = 8.0f;                       // 4B -> 124B
    uint32_t flags    = 1u;                         // 4B -> 128B (bit 0 = active)
};

static_assert(sizeof(LightProbeSHPOD) == 128, "LightProbeSHPOD must be 128 bytes.");
static_assert(alignof(LightProbeSHPOD) == 64, "LightProbeSHPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<LightProbeSHPOD>, "LightProbeSHPOD must be trivially copyable.");

/**
 * @brief Coarse frame telemetry snapshot for `LightingDOD` and `DataOrientedLighting` (64 bytes, `alignas(64)`).
 */
struct alignas(64) LightingBatchTelemetryPOD {
    uint32_t active_light_count     = 0u;   // 4B
    uint32_t visible_light_count    = 0u;   // 4B
    uint32_t shadow_caster_count    = 0u;   // 4B
    uint32_t culled_light_count     = 0u;   // 4B -> 16B
    uint32_t dirty_rid_writes       = 0u;   // 4B
    uint32_t active_modulator_count = 0u;   // 4B
    uint32_t probe_count            = 0u;   // 4B
    uint32_t gpu_packed_light_count = 0u;   // 4B -> 32B
    uint32_t frame_counter          = 0u;   // 4B
    float avg_importance_score      = 0.0f; // 4B -> 40B
    uint64_t total_steps            = 0ULL; // 8B -> 48B
    uint8_t reserved[16]            = {0u}; // 16B -> 64B
};

static_assert(sizeof(LightingBatchTelemetryPOD) == 64, "LightingBatchTelemetryPOD must be 64 bytes.");
static_assert(alignof(LightingBatchTelemetryPOD) == 64, "LightingBatchTelemetryPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<LightingBatchTelemetryPOD>, "LightingBatchTelemetryPOD must be trivially copyable.");

// ============================================================================
// Inline Pure-C++26 Helpers
// ============================================================================

/**
 * @brief Converts sRGB channel `[0, 1]` to linear light space.
 */
[[nodiscard]] inline float srgb_to_linear_channel(float p_srgb) noexcept {
    const float c = std::clamp(p_srgb, 0.0f, 1.0f);
    return (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

/**
 * @brief Converts correlated color temperature in Kelvin (`1000 K`–`40000 K`) to linear RGB.
 */
inline void kelvin_to_linear_rgb(float p_kelvin, float r_rgb[3]) noexcept {
    const float temp = std::clamp(p_kelvin, 1000.0f, 40000.0f) * 0.01f;
    float r = 255.0f;
    float g = 255.0f;
    float b = 255.0f;

    if (temp <= 66.0f) {
        r = 255.0f;
        g = 99.4708025861f * std::log(std::max(temp, 1.0f)) - 161.1195681661f;
        if (temp <= 19.0f) {
            b = 0.0f;
        } else {
            b = 138.5177312231f * std::log(std::max(temp - 10.0f, 1.0f)) - 305.0447927307f;
        }
    } else {
        r = 329.698727446f * std::pow(temp - 60.0f, -0.1332047592f);
        g = 288.1221695283f * std::pow(temp - 60.0f, -0.0755148492f);
        b = 255.0f;
    }

    r_rgb[0] = srgb_to_linear_channel(r / 255.0f);
    r_rgb[1] = srgb_to_linear_channel(g / 255.0f);
    r_rgb[2] = srgb_to_linear_channel(b / 255.0f);
}

/**
 * @brief Computes Rec.709 perceptual luminance from linear RGB channels.
 */
[[nodiscard]] constexpr float compute_rec709_luminance(float p_r, float p_g, float p_b) noexcept {
    return 0.2126f * p_r + 0.7152f * p_g + 0.0722f * p_b;
}

/**
 * @brief Evaluates parametric easing for normalized progress `p_t` clamped to `[0.0f, 1.0f]`.
 */
[[nodiscard]] inline float evaluate_lighting_ease(float p_t, LightmapTransitionEase p_mode) noexcept {
    const float t = std::clamp(p_t, 0.0f, 1.0f);
    switch (p_mode) {
        case LightmapTransitionEase::SMOOTHSTEP:
            return t * t * (3.0f - 2.0f * t);
        case LightmapTransitionEase::EASE_IN:
            return t * t;
        case LightmapTransitionEase::EASE_OUT: {
            const float inv = 1.0f - t;
            return 1.0f - inv * inv;
        }
        case LightmapTransitionEase::EASE_IN_OUT:
            return (t < 0.5f) ? (2.0f * t * t) : (1.0f - std::pow(-2.0f * t + 2.0f, 2.0f) * 0.5f);
        case LightmapTransitionEase::LINEAR:
        default:
            return t;
    }
}

/**
 * @brief Quantizes a 3D world position into a spatial cluster hash / modulo bucket using Tier 0 `SeedStreamPOD`.
 */
[[nodiscard]] inline int64_t compute_light_cluster_key(
    float p_x,
    float p_y,
    float p_z,
    float p_cell_size,
    uint32_t p_lod_tier,
    int32_t p_num_buckets
) noexcept {
    const float inv_cell = 1.0f / std::max(0.1f, p_cell_size);
    const int64_t qx = static_cast<int64_t>(std::floor(p_x * inv_cell));
    const int64_t qy = static_cast<int64_t>(std::floor(p_y * inv_cell));
    const int64_t qz = static_cast<int64_t>(std::floor(p_z * inv_cell));

    const uint64_t hx = static_cast<uint64_t>(qx) * 73856093ULL;
    const uint64_t hy = static_cast<uint64_t>(qy) * 19349663ULL;
    const uint64_t hz = static_cast<uint64_t>(qz) * 83492791ULL;
    const uint64_t packed = hx ^ hy ^ hz ^ (static_cast<uint64_t>(p_lod_tier) << 48);

    SeedStreamPOD stream(packed != 0ULL ? packed : SeedStreamPOD::kDefaultSeed);
    const uint64_t hashed = stream.next_u64();
    if (p_num_buckets > 0) {
        return static_cast<int64_t>(hashed % static_cast<uint64_t>(p_num_buckets));
    }
    return static_cast<int64_t>(hashed & 0x7FFFFFFFFFFFFFFFULL);
}

/**
 * @brief Evaluates real orthonormal L2 Spherical Harmonics basis functions (`Y_0^0`..`Y_2^2`) for unit normal `(nx, ny, nz)`.
 */
inline void evaluate_sh_l2_basis(float p_nx, float p_ny, float p_nz, float r_basis[9]) noexcept {
    r_basis[0] = 0.28209479f;
    r_basis[1] = 0.48860251f * p_ny;
    r_basis[2] = 0.48860251f * p_nz;
    r_basis[3] = 0.48860251f * p_nx;
    r_basis[4] = 1.09254843f * p_nx * p_ny;
    r_basis[5] = 1.09254843f * p_ny * p_nz;
    r_basis[6] = 0.31539157f * (3.0f * p_nz * p_nz - 1.0f);
    r_basis[7] = 1.09254843f * p_nx * p_nz;
    r_basis[8] = 0.54627422f * (p_nx * p_nx - p_ny * p_ny);
}

/**
 * @brief Evaluates cosine-convolved irradiance from an L2 SH probe along normal `(nx, ny, nz)`.
 */
inline void evaluate_sh_irradiance(
    const LightProbeSHPOD &p_probe,
    float p_nx,
    float p_ny,
    float p_nz,
    float r_rgb[3]
) noexcept {
    const float len_sq = p_nx * p_nx + p_ny * p_ny + p_nz * p_nz;
    float nx = 0.0f;
    float ny = 1.0f;
    float nz = 0.0f;
    if (len_sq > 1e-8f) {
        const float inv_len = 1.0f / std::sqrt(len_sq);
        nx = p_nx * inv_len;
        ny = p_ny * inv_len;
        nz = p_nz * inv_len;
    }

    float basis[9];
    evaluate_sh_l2_basis(nx, ny, nz, basis);

    // Cosine lobe convolution factors divided by pi (normalized irradiance).
    constexpr float kA0 = 1.0f;
    constexpr float kA1 = 2.0f / 3.0f;
    constexpr float kA2 = 0.25f;
    constexpr float kConv[9] = {kA0, kA1, kA1, kA1, kA2, kA2, kA2, kA2, kA2};

    float ir = 0.0f;
    float ig = 0.0f;
    float ib = 0.0f;
    for (int k = 0; k < 9; ++k) {
        const float w = basis[k] * kConv[k];
        ir += p_probe.sh_r[k] * w;
        ig += p_probe.sh_g[k] * w;
        ib += p_probe.sh_b[k] * w;
    }

    r_rgb[0] = std::max(0.0f, ir);
    r_rgb[1] = std::max(0.0f, ig);
    r_rgb[2] = std::max(0.0f, ib);
}

} // namespace ideam::core
