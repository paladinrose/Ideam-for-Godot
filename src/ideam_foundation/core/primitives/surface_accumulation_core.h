#pragma once

/**
 * @file surface_accumulation_core.h
 * @brief Pure C++26 DOD PODs and mask evaluators for directional, contact-height, crevice,
 *        and edge-wear surface accumulation layers (rain streaks, grime, soot, snow, wear).
 *
 * @note Layer: Pure C++26 (`ideam_foundation/core/primitives`), zero `godot-cpp` includes.
 * @note Alignment & Layout: `SurfaceAccumulationLayerPOD` is `alignas(64)` and exactly 64 bytes.
 * @note Thread-safety: All free functions are stateless and reentrant.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <type_traits>

namespace ideam::core::primitives {

/**
 * @brief Layer compositing mode for combining multiple accumulation masks.
 */
enum class AccumulationBlendMode : uint8_t {
    OVERLAY  = 0u, ///< Soft screen-like union (`a + b - a * b`).
    MULTIPLY = 1u, ///< Multiplicative masking (`a * b`).
    ADD      = 2u, ///< Additive accumulation clamped to `[0, 1]`.
    MAX_MASK = 3u  ///< Maximum mask envelope (`max(a, b)`).
};

inline constexpr uint8_t kAccumulationFlagActive = 1u << 0;

/**
 * @brief Contiguous POD descriptor for one surface accumulation layer (64 bytes, `alignas(64)`).
 */
struct alignas(64) SurfaceAccumulationLayerPOD {
    float    direction[3]           = {0.0f, -1.0f, 0.0f}; ///< Unit direction vector (e.g., `(0, 1, 0)` up, `(0, -1, 0)` rain/splash).
    float    directional_power      = 1.0f;                ///< Exponent shaping directional dot falloff (`<= 0` disables directional gate).
    float    contact_height_max     = 0.0f;                ///< Height above ground receiving splash/grime (`<= 0` disables height term).
    float    contact_height_falloff = 1.0f;                ///< Exponent shaping contact-height falloff.
    float    crevice_bias           = 0.0f;                ///< Weight applied to cavity/AO input (`[0, 1]`).
    float    edge_wear_bias         = 0.0f;                ///< Weight applied to edge curvature input (`[0, 1]`).
    float    intensity              = 1.0f;                ///< Master layer strength multiplier.
    float    min_threshold          = 0.0f;                ///< Smooth cutoff floor.
    float    max_mask               = 1.0f;                ///< Output clamp ceiling.
    uint32_t layer_hash             = 0u;                  ///< FNV-1a 32-bit hash of the layer name.
    uint8_t  blend_mode             = static_cast<uint8_t>(AccumulationBlendMode::MAX_MASK);
    uint8_t  flags                  = kAccumulationFlagActive;
    uint8_t  reserved[14]           = {0};                 ///< Explicit padding to 64 bytes.
};

static_assert(sizeof(SurfaceAccumulationLayerPOD) == 64, "SurfaceAccumulationLayerPOD must be exactly 64 bytes.");
static_assert(alignof(SurfaceAccumulationLayerPOD) == 64, "SurfaceAccumulationLayerPOD must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<SurfaceAccumulationLayerPOD>, "SurfaceAccumulationLayerPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<SurfaceAccumulationLayerPOD>, "SurfaceAccumulationLayerPOD must be standard layout.");

/**
 * @brief Evaluates a single accumulation layer mask in `[0.0f, max_mask]`.
 */
[[nodiscard]] inline float evaluate_accumulation_mask(
        const SurfaceAccumulationLayerPOD &p_layer,
        const float p_normal[3],
        float p_contact_height,
        float p_crevice_ao = 0.0f,
        float p_edge_curvature = 0.0f) noexcept {
    if ((p_layer.flags & kAccumulationFlagActive) == 0u || p_layer.intensity <= 0.0f) {
        return 0.0f;
    }

    float base = 0.0f;
    if (p_layer.directional_power > 0.0f) {
        const float nlen = std::sqrt(p_normal[0] * p_normal[0] + p_normal[1] * p_normal[1] + p_normal[2] * p_normal[2]);
        const float dlen = std::sqrt(
                p_layer.direction[0] * p_layer.direction[0] +
                p_layer.direction[1] * p_layer.direction[1] +
                p_layer.direction[2] * p_layer.direction[2]);
        if (nlen > 1e-6f && dlen > 1e-6f) {
            const float dot = std::clamp(
                    (p_normal[0] * p_layer.direction[0] +
                     p_normal[1] * p_layer.direction[1] +
                     p_normal[2] * p_layer.direction[2]) / (nlen * dlen),
                    0.0f,
                    1.0f);
            base = std::pow(dot, p_layer.directional_power);
        }
    }

    if (p_layer.contact_height_max > 0.0f) {
        const float h = std::clamp(1.0f - (std::max(0.0f, p_contact_height) / p_layer.contact_height_max), 0.0f, 1.0f);
        const float h_term = std::pow(h, std::max(0.05f, p_layer.contact_height_falloff));
        base = std::max(base, h_term);
    }

    const float crevice_term = std::clamp(p_crevice_ao, 0.0f, 1.0f) * std::max(0.0f, p_layer.crevice_bias);
    const float edge_term = std::clamp(p_edge_curvature, 0.0f, 1.0f) * std::max(0.0f, p_layer.edge_wear_bias);
    float raw = std::clamp((base + crevice_term + edge_term) * p_layer.intensity, 0.0f, 1.0f);

    if (raw <= p_layer.min_threshold) {
        return 0.0f;
    }
    if (p_layer.min_threshold > 0.0f && p_layer.min_threshold < 1.0f) {
        raw = (raw - p_layer.min_threshold) / (1.0f - p_layer.min_threshold);
    }
    return std::clamp(raw, 0.0f, std::clamp(p_layer.max_mask, 0.0f, 1.0f));
}

/**
 * @brief Combines all active layers into a single accumulation mask in `[0.0f, 1.0f]`.
 */
[[nodiscard]] inline float combine_accumulation_layers(
        std::span<const SurfaceAccumulationLayerPOD> p_layers,
        const float p_normal[3],
        float p_contact_height,
        float p_crevice_ao = 0.0f,
        float p_edge_curvature = 0.0f) noexcept {
    float acc = 0.0f;
    bool has_any = false;
    for (const SurfaceAccumulationLayerPOD &layer : p_layers) {
        if ((layer.flags & kAccumulationFlagActive) == 0u) {
            continue;
        }
        const float m = evaluate_accumulation_mask(layer, p_normal, p_contact_height, p_crevice_ao, p_edge_curvature);
        if (!has_any) {
            acc = m;
            has_any = true;
            continue;
        }
        switch (static_cast<AccumulationBlendMode>(layer.blend_mode)) {
            case AccumulationBlendMode::OVERLAY:
                acc = std::clamp(acc + m - acc * m, 0.0f, 1.0f);
                break;
            case AccumulationBlendMode::MULTIPLY:
                acc = std::clamp(acc * m, 0.0f, 1.0f);
                break;
            case AccumulationBlendMode::ADD:
                acc = std::clamp(acc + m, 0.0f, 1.0f);
                break;
            case AccumulationBlendMode::MAX_MASK:
                acc = std::max(acc, m);
                break;
        }
    }
    return acc;
}

} // namespace ideam::core::primitives
