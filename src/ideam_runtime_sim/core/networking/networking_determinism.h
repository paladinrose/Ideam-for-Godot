#pragma once

/**
 * @file networking_determinism.h
 * @brief Cross-architecture `strict_ieee` deterministic float canonicalization,
 *        Q16.16/Q32.32 fixed-point math, and IEEE-754 environment verification.
 *
 * @note Layer: Pure C++26 (`ideam_runtime_sim/core/networking`), zero `godot-cpp` dependencies.
 */

#include <algorithm>
#include <bit>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <limits>
#include <type_traits>

#ifndef IDEAM_STRICT_IEEE
#define IDEAM_STRICT_IEEE 0
#endif

namespace ideam::core {

/**
 * @brief 64-byte POD summarizing runtime deterministic compliance.
 */
struct alignas(64) DeterministicEnvironmentReportPOD {
    uint32_t strict_ieee_macro     = 0u;
    uint32_t is_iec559_float       = 0u;
    uint32_t is_iec559_double      = 0u;
    uint32_t is_little_endian      = 0u;
    uint32_t rounding_mode_nearest = 0u;
    uint32_t simd_mode_code        = 0u;
    uint32_t pointer_size_bytes    = 0u;
    uint32_t deterministic_ready   = 0u;
    uint8_t reserved[32]           = {};
};
static_assert(std::is_trivially_copyable_v<DeterministicEnvironmentReportPOD>,
              "DeterministicEnvironmentReportPOD must be trivially copyable!");
static_assert(sizeof(DeterministicEnvironmentReportPOD) == 64,
              "DeterministicEnvironmentReportPOD must be exactly 64 bytes!");

namespace networking {

/**
 * @brief Returns `true` when compiled with `strict_ieee=yes` (`IDEAM_STRICT_IEEE=1`).
 */
[[nodiscard]] constexpr bool is_strict_ieee_build() noexcept {
    return (IDEAM_STRICT_IEEE != 0);
}

/**
 * @brief Canonicalizes IEEE-754 binary32 values for deterministic cross-peer hashing and wire packing.
 *
 * - Normalizes `-0.0f` to `+0.0f`.
 * - Normalizes all NaN payloads to canonical quiet NaN (`0x7FC00000u`).
 * - Optionally flushes subnormal values to `+0.0f`.
 */
[[nodiscard]] inline float canonicalize_float32(float p_val, bool p_flush_subnormals = true) noexcept {
    uint32_t bits = std::bit_cast<uint32_t>(p_val);
    const uint32_t abs_bits = bits & 0x7FFFFFFFu;
    if (abs_bits == 0u) {
        return 0.0f;
    }
    if (abs_bits > 0x7F800000u) {
        return std::bit_cast<float>(0x7FC00000u);
    }
    if (p_flush_subnormals && abs_bits < 0x00800000u) {
        return 0.0f;
    }
    return p_val;
}

/**
 * @brief Canonicalizes IEEE-754 binary64 values for deterministic cross-peer hashing and wire packing.
 */
[[nodiscard]] inline double canonicalize_float64(double p_val, bool p_flush_subnormals = true) noexcept {
    uint64_t bits = std::bit_cast<uint64_t>(p_val);
    const uint64_t abs_bits = bits & 0x7FFFFFFFFFFFFFFFULL;
    if (abs_bits == 0ULL) {
        return 0.0;
    }
    if (abs_bits > 0x7FF0000000000000ULL) {
        return std::bit_cast<double>(0x7FF8000000000000ULL);
    }
    if (p_flush_subnormals && abs_bits < 0x0010000000000000ULL) {
        return 0.0;
    }
    return p_val;
}

// ============================================================================
// Cross-ISA Q16.16 & Q32.32 Fixed-Point Helpers
// ============================================================================

inline constexpr double Q16_16_SCALE = 65536.0;
inline constexpr double Q32_32_SCALE = 4294967296.0;

[[nodiscard]] inline int32_t fixed_q16_from_float(float p_val) noexcept {
    if (!std::isfinite(p_val)) {
        return 0;
    }
    const double scaled = static_cast<double>(p_val) * Q16_16_SCALE;
    const double clamped = std::clamp(scaled, -2147483648.0, 2147483647.0);
    return static_cast<int32_t>(std::llround(clamped));
}

[[nodiscard]] constexpr float fixed_q16_to_float(int32_t p_q) noexcept {
    return static_cast<float>(static_cast<double>(p_q) / Q16_16_SCALE);
}

[[nodiscard]] constexpr int32_t fixed_q16_mul(int32_t p_a, int32_t p_b) noexcept {
    const int64_t prod = (static_cast<int64_t>(p_a) * static_cast<int64_t>(p_b)) >> 16;
    if (prod > INT32_MAX) return INT32_MAX;
    if (prod < INT32_MIN) return INT32_MIN;
    return static_cast<int32_t>(prod);
}

[[nodiscard]] constexpr int32_t fixed_q16_div(int32_t p_a, int32_t p_b) noexcept {
    if (p_b == 0) {
        return (p_a >= 0) ? INT32_MAX : INT32_MIN;
    }
    const int64_t num = static_cast<int64_t>(p_a) << 16;
    const int64_t q   = num / static_cast<int64_t>(p_b);
    if (q > INT32_MAX) return INT32_MAX;
    if (q < INT32_MIN) return INT32_MIN;
    return static_cast<int32_t>(q);
}

[[nodiscard]] inline int64_t fixed_q32_from_double(double p_val) noexcept {
    if (!std::isfinite(p_val)) {
        return 0;
    }
    const double scaled = p_val * Q32_32_SCALE;
    const double clamped = std::clamp(scaled, -9223372036854775808.0, 9223372036854774784.0);
    return static_cast<int64_t>(std::llround(clamped));
}

[[nodiscard]] constexpr double fixed_q32_to_double(int64_t p_q) noexcept {
    return static_cast<double>(p_q) / Q32_32_SCALE;
}

/**
 * @brief Probes the active compilation & IEEE-754 floating-point runtime environment.
 */
[[nodiscard]] inline DeterministicEnvironmentReportPOD verify_deterministic_environment() noexcept {
    DeterministicEnvironmentReportPOD report{};
    report.strict_ieee_macro     = is_strict_ieee_build() ? 1u : 0u;
    report.is_iec559_float       = std::numeric_limits<float>::is_iec559 ? 1u : 0u;
    report.is_iec559_double      = std::numeric_limits<double>::is_iec559 ? 1u : 0u;
    report.is_little_endian      = (std::endian::native == std::endian::little) ? 1u : 0u;
    report.rounding_mode_nearest = (std::fegetround() == FE_TONEAREST) ? 1u : 0u;
    report.pointer_size_bytes    = static_cast<uint32_t>(sizeof(void *));
#if defined(__AVX512F__)
    report.simd_mode_code = 3u;
#elif defined(__AVX2__)
    report.simd_mode_code = 2u;
#elif defined(__SSE2__) || defined(_M_X64) || defined(_M_AMD64)
    report.simd_mode_code = 1u;
#else
    report.simd_mode_code = 0u;
#endif
    report.deterministic_ready = (report.strict_ieee_macro != 0u &&
                                  report.is_iec559_float != 0u &&
                                  report.is_iec559_double != 0u &&
                                  report.rounding_mode_nearest != 0u)
                                     ? 1u
                                     : 0u;
    return report;
}

} // namespace networking
} // namespace ideam::core
