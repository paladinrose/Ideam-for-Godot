#pragma once

/**
 * @file palette_budget_core.h
 * @brief Pure C++26 DOD PODs and HSV/value/contrast clamping math for chromatic budgeting
 *        ("Squint Test" envelopes + focal/hero outlier bypass).
 *
 * @note Layer: Pure C++26 (`ideam_foundation/core/primitives`), zero `godot-cpp` includes.
 * @note Alignment & Layout: `LinearColorPOD`/`HsvColorPOD` are `alignas(16)` (16B);
 *       `PaletteTierClampPOD` and `PaletteSwatchPOD` are `alignas(32)` (32B).
 * @note Thread-safety: All free functions are stateless and reentrant.
 */

#include "core/utilities/seed_stream.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <type_traits>

namespace ideam::core::primitives {

/**
 * @brief 16-byte RGBA color POD matching Godot `Color` channel order.
 */
struct alignas(16) LinearColorPOD {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

static_assert(sizeof(LinearColorPOD) == 16, "LinearColorPOD must be exactly 16 bytes.");
static_assert(alignof(LinearColorPOD) == 16, "LinearColorPOD must be 16-byte aligned.");
static_assert(std::is_trivially_copyable_v<LinearColorPOD>, "LinearColorPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<LinearColorPOD>, "LinearColorPOD must be standard layout.");

/**
 * @brief 16-byte HSVA color POD (`h` in `[0, 1)`, `s` and `v` in `[0, 1]`).
 */
struct alignas(16) HsvColorPOD {
    float h = 0.0f;
    float s = 0.0f;
    float v = 0.0f;
    float a = 1.0f;
};

static_assert(sizeof(HsvColorPOD) == 16, "HsvColorPOD must be exactly 16 bytes.");
static_assert(alignof(HsvColorPOD) == 16, "HsvColorPOD must be 16-byte aligned.");
static_assert(std::is_trivially_copyable_v<HsvColorPOD>, "HsvColorPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<HsvColorPOD>, "HsvColorPOD must be standard layout.");

/**
 * @brief Per-focus-tier HSV saturation, value, contrast, and hue-shift clamp envelope.
 * @note Size: 32 bytes (`alignas(32)`), trivially copyable.
 */
struct alignas(32) PaletteTierClampPOD {
    float   min_saturation  = 0.0f;  ///< Minimum allowed HSV saturation.
    float   max_saturation  = 0.55f; ///< Maximum allowed HSV saturation.
    float   min_value       = 0.15f; ///< Minimum allowed HSV value (brightness).
    float   max_value       = 0.78f; ///< Maximum allowed HSV value (brightness).
    float   hue_shift_limit = 0.08f; ///< Max symmetric hue jitter radius in `[0, 0.5]`.
    float   contrast_scale  = 1.0f;  ///< Value contrast multiplier around tier midpoint.
    uint8_t focus_tier      = 0u;    ///< `FocusTier` cast to `uint8_t`.
    uint8_t bypass_clamp    = 0u;    ///< Non-zero skips clamping (focal/hero outlier bypass).
    uint8_t reserved[6]     = {0};   ///< Explicit padding to 32 bytes.
};

static_assert(sizeof(PaletteTierClampPOD) == 32, "PaletteTierClampPOD must be exactly 32 bytes.");
static_assert(alignof(PaletteTierClampPOD) == 32, "PaletteTierClampPOD must be 32-byte aligned.");
static_assert(std::is_trivially_copyable_v<PaletteTierClampPOD>, "PaletteTierClampPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<PaletteTierClampPOD>, "PaletteTierClampPOD must be standard layout.");

/**
 * @brief Contiguous POD descriptor for a palette swatch role and jitter envelope.
 * @note Size: 32 bytes (`alignas(32)`), trivially copyable.
 */
struct alignas(32) PaletteSwatchPOD {
    LinearColorPOD color      = {0.5f, 0.5f, 0.5f, 1.0f}; ///< Base swatch RGBA color.
    uint32_t       role_hash  = 0u;                       ///< FNV-1a 32-bit hash of the role name.
    float          hue_jitter = 0.02f;                    ///< Random hue offset radius.
    float          val_jitter = 0.05f;                    ///< Random value offset radius.
    uint8_t        focus_tier = 0u;                       ///< Preferred `FocusTier`.
    uint8_t        is_accent  = 0u;                       ///< Non-zero marks rationed pop accent swatches.
    uint8_t        reserved[2] = {0};                     ///< Explicit padding to 32 bytes.
};

static_assert(sizeof(PaletteSwatchPOD) == 32, "PaletteSwatchPOD must be exactly 32 bytes.");
static_assert(alignof(PaletteSwatchPOD) == 32, "PaletteSwatchPOD must be 32-byte aligned.");
static_assert(std::is_trivially_copyable_v<PaletteSwatchPOD>, "PaletteSwatchPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<PaletteSwatchPOD>, "PaletteSwatchPOD must be standard layout.");

/**
 * @brief Converts an RGBA color to HSVA (`h` wrapped to `[0, 1)`, alpha preserved).
 * @param p_rgb Input RGB(A) color.
 * @return Equivalent HSV(A) color.
 */
[[nodiscard]] inline HsvColorPOD rgb_to_hsv(const LinearColorPOD &p_rgb) noexcept {
    const float r = p_rgb.r;
    const float g = p_rgb.g;
    const float b = p_rgb.b;

    const float cmax = std::max({r, g, b});
    const float cmin = std::min({r, g, b});
    const float delta = cmax - cmin;

    HsvColorPOD out;
    out.v = cmax;
    out.a = p_rgb.a;
    out.s = (cmax > 1e-6f) ? (delta / cmax) : 0.0f;

    if (delta <= 1e-6f) {
        out.h = 0.0f;
    } else if (cmax == r) {
        out.h = (g - b) / delta;
        if (out.h < 0.0f) {
            out.h += 6.0f;
        }
        out.h /= 6.0f;
    } else if (cmax == g) {
        out.h = (((b - r) / delta) + 2.0f) / 6.0f;
    } else {
        out.h = (((r - g) / delta) + 4.0f) / 6.0f;
    }

    out.h -= std::floor(out.h);
    return out;
}

/**
 * @brief Converts an HSVA color back to RGBA (`h` wrapped into `[0, 1)`, alpha preserved).
 * @param p_hsv Input HSV(A) color.
 * @return Equivalent RGB(A) color.
 */
[[nodiscard]] inline LinearColorPOD hsv_to_rgb(const HsvColorPOD &p_hsv) noexcept {
    const float v = std::max(0.0f, p_hsv.v);
    const float s = std::clamp(p_hsv.s, 0.0f, 1.0f);
    if (s <= 1e-6f) {
        return {v, v, v, p_hsv.a};
    }

    float h = p_hsv.h - std::floor(p_hsv.h);
    const float h6 = h * 6.0f;
    const int sector = static_cast<int>(std::floor(h6)) % 6;
    const float f = h6 - std::floor(h6);
    const float p = v * (1.0f - s);
    const float q = v * (1.0f - s * f);
    const float t = v * (1.0f - s * (1.0f - f));

    switch (sector) {
        case 0: return {v, t, p, p_hsv.a};
        case 1: return {q, v, p, p_hsv.a};
        case 2: return {p, v, t, p_hsv.a};
        case 3: return {p, q, v, p_hsv.a};
        case 4: return {t, p, v, p_hsv.a};
        default: return {v, p, q, p_hsv.a};
    }
}

/**
 * @brief Clamps a color into a tier's HSV saturation/value/contrast envelope unless bypassed.
 * @param p_color Input RGBA color.
 * @param p_clamp Tier clamp envelope.
 * @param p_force_bypass When `true`, returns `p_color` unmodified regardless of `p_clamp.bypass_clamp`.
 * @return Clamped (or bypassed) RGBA color with original alpha preserved.
 */
[[nodiscard]] inline LinearColorPOD clamp_color(
        const LinearColorPOD &p_color,
        const PaletteTierClampPOD &p_clamp,
        bool p_force_bypass = false) noexcept {
    if (p_force_bypass || p_clamp.bypass_clamp != 0u) {
        return p_color;
    }

    const float min_s = std::clamp(std::min(p_clamp.min_saturation, p_clamp.max_saturation), 0.0f, 1.0f);
    const float max_s = std::clamp(std::max(p_clamp.min_saturation, p_clamp.max_saturation), 0.0f, 1.0f);
    const float min_v = std::max(0.0f, std::min(p_clamp.min_value, p_clamp.max_value));
    const float max_v = std::max(0.0f, std::max(p_clamp.min_value, p_clamp.max_value));

    HsvColorPOD hsv = rgb_to_hsv(p_color);
    if (std::isfinite(p_clamp.contrast_scale) && p_clamp.contrast_scale != 1.0f) {
        const float mid_v = 0.5f * (min_v + max_v);
        hsv.v = mid_v + (hsv.v - mid_v) * p_clamp.contrast_scale;
    }
    hsv.s = std::clamp(hsv.s, min_s, max_s);
    hsv.v = std::clamp(hsv.v, min_v, max_v);
    return hsv_to_rgb(hsv);
}

/**
 * @brief Clamps an entire contiguous batch of RGBA colors in place against `p_clamp`.
 * @param r_colors Mutable span of RGBA colors.
 * @param p_clamp Tier clamp envelope.
 * @param p_force_bypass When `true`, leaves all colors untouched.
 */
inline void clamp_color_batch(
        std::span<LinearColorPOD> r_colors,
        const PaletteTierClampPOD &p_clamp,
        bool p_force_bypass = false) noexcept {
    if (p_force_bypass || p_clamp.bypass_clamp != 0u) {
        return;
    }
    for (LinearColorPOD &c : r_colors) {
        c = clamp_color(c, p_clamp, false);
    }
}

/**
 * @brief Samples a jittered variation of `p_swatch` clamped by `p_clamp` (respecting hero/force bypass).
 * @param p_swatch Source swatch descriptor.
 * @param p_clamp Tier clamp envelope.
 * @param r_rng Caller-owned deterministic RNG stream.
 * @param p_force_bypass When `true`, skips clamping after jittering.
 * @return Jittered and clamped RGBA color.
 */
[[nodiscard]] inline LinearColorPOD sample_swatch_color(
        const PaletteSwatchPOD &p_swatch,
        const PaletteTierClampPOD &p_clamp,
        SeedStreamPOD &r_rng,
        bool p_force_bypass = false) noexcept {
    HsvColorPOD hsv = rgb_to_hsv(p_swatch.color);
    const float hue_lim = (p_force_bypass || p_clamp.bypass_clamp != 0u)
        ? std::max(0.0f, p_swatch.hue_jitter)
        : std::min(std::max(0.0f, p_swatch.hue_jitter), std::max(0.0f, p_clamp.hue_shift_limit));
    if (hue_lim > 0.0f) {
        hsv.h += r_rng.next_float_range(-hue_lim, hue_lim);
        hsv.h -= std::floor(hsv.h);
    }
    if (p_swatch.val_jitter > 0.0f) {
        hsv.v = std::max(0.0f, hsv.v + r_rng.next_float_range(-p_swatch.val_jitter, p_swatch.val_jitter));
    }
    return clamp_color(hsv_to_rgb(hsv), p_clamp, p_force_bypass);
}

} // namespace ideam::core::primitives
