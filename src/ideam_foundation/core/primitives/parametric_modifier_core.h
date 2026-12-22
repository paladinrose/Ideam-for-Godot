#pragma once

/**
 * @file parametric_modifier_core.h
 * @brief Pure C++26 DOD PODs and sanitization helpers for named boolean flags, bounded scalar
 *        dials, and stepped integer modifiers (project-wide or local override scopes).
 *
 * @note Layer: Pure C++26 (`ideam_foundation/core/primitives`), zero `godot-cpp` includes.
 * @note Alignment & Layout: `ModifierFieldPOD` is `alignas(32)` and exactly 32 bytes,
 *       trivially copyable for direct embedding in DOD buffers.
 * @note Thread-safety: All free functions are stateless and reentrant.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <type_traits>

namespace ideam::core::primitives {

/**
 * @brief Value representation kind for a `ModifierFieldPOD` entry.
 */
enum class ModifierFieldKind : uint8_t {
    BOOL_FLAG   = 0u, ///< Binary boolean flag encoded as `0.0f` or `1.0f`.
    SCALAR_DIAL = 1u, ///< Continuous bounded floating-point dial with optional step snap.
    INT_STEP    = 2u  ///< Discrete bounded integer dial rounded to integer steps.
};

/**
 * @brief Resolution scope for a modifier field.
 */
enum class ModifierScope : uint8_t {
    PROJECT_GLOBAL = 0u, ///< Project-wide baseline constraint/tone dial.
    LOCAL_OVERRIDE = 1u  ///< Scene/cluster/entity-level override dial.
};

inline constexpr uint8_t kModifierFieldFlagActive = 1u << 0;

/**
 * @brief Contiguous POD descriptor for a named boolean flag, scalar dial, or integer dial.
 * @note Size: 32 bytes (`alignas(32)`), trivially copyable.
 */
struct alignas(32) ModifierFieldPOD {
    uint32_t name_hash     = 0u;   ///< FNV-1a 32-bit hash of the field name.
    float    min_value     = 0.0f; ///< Inclusive minimum value (`0.0f` for bool flags).
    float    default_value = 0.0f; ///< Default value within `[min_value, max_value]`.
    float    max_value     = 1.0f; ///< Inclusive maximum value (`1.0f` for bool flags).
    float    step          = 0.0f; ///< Optional quantization increment (`0.0f` = continuous).
    uint8_t  kind          = static_cast<uint8_t>(ModifierFieldKind::SCALAR_DIAL); ///< Field kind.
    uint8_t  scope         = static_cast<uint8_t>(ModifierScope::PROJECT_GLOBAL);  ///< Scope tier.
    uint8_t  flags         = kModifierFieldFlagActive; ///< Bit 0: active.
    uint8_t  reserved[9]   = {0};  ///< Explicit padding to 32 bytes.
};

static_assert(sizeof(ModifierFieldPOD) == 32, "ModifierFieldPOD must be exactly 32 bytes.");
static_assert(alignof(ModifierFieldPOD) == 32, "ModifierFieldPOD must be 32-byte aligned.");
static_assert(std::is_trivially_copyable_v<ModifierFieldPOD>, "ModifierFieldPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<ModifierFieldPOD>, "ModifierFieldPOD must be standard layout.");

/**
 * @brief Coerces, snaps, and clamps a raw numeric value to conform to `p_field`.
 * @param p_field Schema field descriptor.
 * @param p_raw Raw caller-supplied float value.
 * @return Sanitized float obeying kind, step, and `[min, max]` bounds.
 */
[[nodiscard]] inline float sanitize_modifier_value(
        const ModifierFieldPOD &p_field,
        float p_raw) noexcept {
    if (!std::isfinite(p_raw)) {
        p_raw = p_field.default_value;
    }

    const auto kind = static_cast<ModifierFieldKind>(p_field.kind);
    if (kind == ModifierFieldKind::BOOL_FLAG) {
        return (p_raw >= 0.5f) ? 1.0f : 0.0f;
    }

    const float lo = std::min(p_field.min_value, p_field.max_value);
    const float hi = std::max(p_field.min_value, p_field.max_value);
    float val = std::clamp(p_raw, lo, hi);

    if (kind == ModifierFieldKind::INT_STEP) {
        const float step = (p_field.step >= 1.0f) ? std::round(p_field.step) : 1.0f;
        const float steps = std::round((val - lo) / step);
        val = std::clamp(lo + steps * step, std::ceil(lo), std::floor(hi) >= std::ceil(lo) ? std::floor(hi) : hi);
        val = std::round(val);
        val = std::clamp(val, lo, hi);
    } else if (p_field.step > 0.0f && std::isfinite(p_field.step)) {
        const float steps = std::round((val - lo) / p_field.step);
        val = std::clamp(lo + steps * p_field.step, lo, hi);
    }

    return val;
}

/**
 * @brief Maps a sanitized modifier value into normalized `[0.0f, 1.0f]` dial space.
 * @param p_field Schema field descriptor.
 * @param p_val Raw or sanitized value.
 * @return Normalized value in `[0.0f, 1.0f]` (`0.0f` if degenerate range).
 */
[[nodiscard]] inline float normalize_dial_value(
        const ModifierFieldPOD &p_field,
        float p_val) noexcept {
    const auto kind = static_cast<ModifierFieldKind>(p_field.kind);
    if (kind == ModifierFieldKind::BOOL_FLAG) {
        return (p_val >= 0.5f) ? 1.0f : 0.0f;
    }
    const float lo = std::min(p_field.min_value, p_field.max_value);
    const float hi = std::max(p_field.min_value, p_field.max_value);
    const float span = hi - lo;
    if (span <= 0.0f) {
        return 0.0f;
    }
    return std::clamp((p_val - lo) / span, 0.0f, 1.0f);
}

/**
 * @brief Component-wise linear interpolation between two modifier dial vectors.
 * @param p_a Start dial vector (`t = 0`).
 * @param p_b End dial vector (`t = 1`).
 * @param p_t Blend factor clamped to `[0.0f, 1.0f]`.
 * @param r_out Output span receiving interpolated values.
 */
inline void lerp_modifier_vector(
        std::span<const float> p_a,
        std::span<const float> p_b,
        float p_t,
        std::span<float> r_out) noexcept {
    const float t = std::clamp(p_t, 0.0f, 1.0f);
    const size_t count = std::min({p_a.size(), p_b.size(), r_out.size()});
    for (size_t i = 0; i < count; ++i) {
        r_out[i] = p_a[i] + (p_b[i] - p_a[i]) * t;
    }
}

} // namespace ideam::core::primitives
