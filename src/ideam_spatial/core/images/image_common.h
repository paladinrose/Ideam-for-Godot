#pragma once

/**
 * @file image_common.h
 * @brief Pure C++26 DOD image PODs, enums, border/kernel helpers, and 2D blit clipping
 *        for `ideam_spatial/core/images/`.
 *
 * Strictly isolated from `godot_cpp` so `core/images/` compiles cleanly under `pure_core_env`
 * and can be shared across `ideam_spatial` domains and downstream Tier 2 packs.
 *
 * @note Memory & ABI:
 *       - Hot POD types enforce `alignas(16)` or `alignas(64)` and are verified with
 *         `static_assert(std::is_trivially_copyable_v<...>)` and `sizeof`.
 *       - All helpers are header-only inline/constexpr with zero heap allocations.
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <type_traits>

namespace ideam::core {

/**
 * @brief Canonical pixel layout formats supported by DOD image kernels.
 */
enum class ImagePixelFormat : uint8_t {
    R8      = 0, ///< 8-bit unsigned single-channel scalar.
    R32F    = 1, ///< 32-bit IEEE float single-channel scalar.
    RGBA8   = 2, ///< 8-bit unsigned 4-channel RGBA.
    RGBA32F = 3  ///< 32-bit IEEE float 4-channel RGBA.
};

/**
 * @brief Color channel index selector for extraction and packing operations.
 */
enum class ImageChannelIndex : uint8_t {
    RED   = 0,
    GREEN = 1,
    BLUE  = 2,
    ALPHA = 3
};

/**
 * @brief Border sampling mode for 2D spatial stencil and gradient kernels.
 */
enum class ImageBorderMode : uint8_t {
    CLAMP = 0, ///< Clamp out-of-range coordinates to `[0, dim - 1]`.
    WRAP  = 1  ///< Toroidal wrap modulo `dim`.
};

/**
 * @brief 3x3 finite-difference convolution kernel for heightmap-to-normal conversion.
 */
enum class HeightmapGradientKernel : uint8_t {
    SOBEL_3X3  = 0, ///< Standard 3x3 Sobel operator (weights 1, 2, 1).
    SCHARR_3X3 = 1  ///< Rotational-symmetry-optimized 3x3 Scharr operator (weights 3, 10, 3).
};

/**
 * @brief Mathematical morphology operation selector.
 */
enum class ImageMorphologicalOp : uint8_t {
    ERODE                  = 0,
    DILATE                 = 1,
    OPEN                   = 2,
    CLOSE                  = 3,
    MORPHOLOGICAL_GRADIENT = 4
};

/**
 * @brief Structuring element neighborhood shape for morphological filtering.
 */
enum class ImageStructuringShape : uint8_t {
    BOX   = 0,
    CROSS = 1,
    DISK  = 2
};

/**
 * @brief Downsampling filter mode for 2x2 hierarchical mipmap generation.
 */
enum class MipmapFilterMode : uint8_t {
    BOX_2X2     = 0,
    LANCZOS_2   = 1,
    MAX_POOLING = 2,
    MIN_POOLING = 3
};

/**
 * @brief 16-byte SIMD-aligned 32-bit float RGBA pixel POD.
 * @note Alignment & Size: `alignas(16)`, `16` bytes, trivially copyable.
 *       Layout matches `godot::Color` (`r, g, b, a` floats) bit-for-bit.
 */
struct alignas(16) PixelRGBA32FPOD {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

static_assert(std::is_trivially_copyable_v<PixelRGBA32FPOD>, "PixelRGBA32FPOD must be trivially copyable.");
static_assert(sizeof(PixelRGBA32FPOD) == 16, "PixelRGBA32FPOD must be 16 bytes.");

/**
 * @brief 64-byte cache-line-aligned descriptor for a 2D DOD image buffer.
 * @note Alignment & Size: `alignas(64)`, `64` bytes, trivially copyable.
 */
struct alignas(64) ImageDescriptorPOD {
    int32_t width                 = 0;
    int32_t height                = 0;
    uint32_t row_stride_bytes     = 0;
    uint32_t element_stride_bytes = 0;

    ImagePixelFormat format = ImagePixelFormat::RGBA32F;
    uint8_t channels        = 4;
    uint8_t mip_levels      = 1;
    uint8_t flags           = 0;

    uint32_t buffer_id          = 0xFFFFFFFFu;
    uint8_t reserved_padding[40] = {0};
};

static_assert(std::is_trivially_copyable_v<ImageDescriptorPOD>, "ImageDescriptorPOD must be trivially copyable.");
static_assert(sizeof(ImageDescriptorPOD) == 64, "ImageDescriptorPOD must be 64 bytes.");

/**
 * @brief 64-byte cache-line-aligned luminance histogram summary POD.
 * @note Alignment & Size: `alignas(64)`, `64` bytes, trivially copyable.
 */
struct alignas(64) ImageHistogramStatsPOD {
    float min_luma     = 0.0f;
    float max_luma     = 0.0f;
    float mean_luma    = 0.0f;
    float std_dev_luma = 0.0f;

    uint64_t pixel_count   = 0;
    uint32_t peak_bin      = 0;
    uint32_t peak_bin_count = 0;

    float p05_luma        = 0.0f;
    float p50_luma        = 0.0f;
    float p95_luma        = 0.0f;
    uint32_t non_zero_bins = 0;

    uint8_t reserved_padding[16] = {0};
};

static_assert(std::is_trivially_copyable_v<ImageHistogramStatsPOD>, "ImageHistogramStatsPOD must be trivially copyable.");
static_assert(sizeof(ImageHistogramStatsPOD) == 64, "ImageHistogramStatsPOD must be 64 bytes.");

/**
 * @brief 32-byte clipped 2D rectangle blit coordinates (`src`, `dst`, and `extent`).
 * @note Alignment & Size: `alignas(16)`, `32` bytes, trivially copyable.
 */
struct alignas(16) ImageBlitRect2DPOD {
    int32_t src_x  = 0;
    int32_t src_y  = 0;
    int32_t dst_x  = 0;
    int32_t dst_y  = 0;
    int32_t width  = 0;
    int32_t height = 0;
    int32_t pad0   = 0;
    int32_t pad1   = 0;

    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return width > 0 && height > 0;
    }
};

static_assert(std::is_trivially_copyable_v<ImageBlitRect2DPOD>, "ImageBlitRect2DPOD must be trivially copyable.");
static_assert(sizeof(ImageBlitRect2DPOD) == 32, "ImageBlitRect2DPOD must be 32 bytes.");

/**
 * @brief Computes Rec.709 perceptual luminance clamped to `[0.0, 1.0]`.
 */
[[nodiscard]] inline constexpr float rec709_luma(float p_r, float p_g, float p_b) noexcept {
    return std::clamp(0.2126f * p_r + 0.7152f * p_g + 0.0722f * p_b, 0.0f, 1.0f);
}

/**
 * @brief Computes Rec.709 perceptual luminance from a `PixelRGBA32FPOD` clamped to `[0.0, 1.0]`.
 */
[[nodiscard]] inline constexpr float rec709_luma(const PixelRGBA32FPOD &p_pixel) noexcept {
    return rec709_luma(p_pixel.r, p_pixel.g, p_pixel.b);
}

/**
 * @brief Resolves a 1D pixel coordinate under clamp or toroidal wrap border rules.
 */
[[nodiscard]] inline constexpr int32_t sample_coord_1d(
    int32_t p_coord,
    int32_t p_dim,
    ImageBorderMode p_mode
) noexcept {
    if (p_dim <= 1) {
        return 0;
    }
    if (p_mode == ImageBorderMode::WRAP) {
        return ((p_coord % p_dim) + p_dim) % p_dim;
    }
    return std::clamp(p_coord, 0, p_dim - 1);
}

/**
 * @brief Computes raised-cosine border crossfade weight in `[0.0, 1.0]` for seamless tiling.
 * @param p_coord Pixel coordinate along an axis.
 * @param p_dim Axis dimension in pixels.
 * @param p_margin_ratio Normalized border crossfade margin ratio.
 */
[[nodiscard]] inline float smooth_edge_weight(
    int32_t p_coord,
    int32_t p_dim,
    float p_margin_ratio
) noexcept {
    const float dist_to_border = static_cast<float>(std::min(p_coord, p_dim - 1 - p_coord));
    const float margin         = std::max(1.0f, static_cast<float>(p_dim) * p_margin_ratio);
    if (dist_to_border >= margin) {
        return 1.0f;
    }
    const float u = dist_to_border / margin;
    return 0.5f - 0.5f * std::cos(u * std::numbers::pi_v<float>);
}

/**
 * @brief Evaluates the 2-lobe Lanczos windowed sinc kernel at offset `p_x`.
 */
[[nodiscard]] inline float lanczos2_weight(float p_x) noexcept {
    const float ax = std::abs(p_x);
    if (ax < 1e-6f) {
        return 1.0f;
    }
    if (ax >= 2.0f) {
        return 0.0f;
    }
    const float px = std::numbers::pi_v<float> * ax;
    return (std::sin(px) / px) * (std::sin(px * 0.5f) / (px * 0.5f));
}

/**
 * @brief Tests whether relative offset `(p_dx, p_dy)` lies inside the structuring element.
 */
[[nodiscard]] inline constexpr bool in_structuring_element(
    int32_t p_dx,
    int32_t p_dy,
    int32_t p_radius,
    ImageStructuringShape p_shape
) noexcept {
    if (p_shape == ImageStructuringShape::CROSS) {
        return (p_dx == 0 || p_dy == 0);
    }
    if (p_shape == ImageStructuringShape::DISK) {
        return (p_dx * p_dx + p_dy * p_dy) <= (p_radius * p_radius);
    }
    return true;
}

/**
 * @brief Returns byte size per pixel for a canonical `ImagePixelFormat`.
 */
[[nodiscard]] inline constexpr uint32_t image_bytes_per_pixel(ImagePixelFormat p_format) noexcept {
    switch (p_format) {
        case ImagePixelFormat::R8:      return 1u;
        case ImagePixelFormat::R32F:    return 4u;
        case ImagePixelFormat::RGBA8:   return 4u;
        case ImagePixelFormat::RGBA32F: return 16u;
        default:                        return 16u;
    }
}

/**
 * @brief Returns channel count (`1` or `4`) for a canonical `ImagePixelFormat`.
 */
[[nodiscard]] inline constexpr uint8_t image_channel_count(ImagePixelFormat p_format) noexcept {
    switch (p_format) {
        case ImagePixelFormat::R8:      return 1u;
        case ImagePixelFormat::R32F:    return 1u;
        case ImagePixelFormat::RGBA8:   return 4u;
        case ImagePixelFormat::RGBA32F: return 4u;
        default:                        return 4u;
    }
}

/**
 * @brief Clips a 2D source-to-destination blit rectangle against source and destination bounds.
 *
 * Non-positive `p_src_w`/`p_src_h` or `p_dst_w`/`p_dst_h` leave that upper bound unconstrained
 * while still clipping negative origins and synchronizing paired `src`/`dst` offsets.
 *
 * @return Clipped `ImageBlitRect2DPOD` (`is_valid() == false` if fully clipped).
 */
[[nodiscard]] inline constexpr ImageBlitRect2DPOD clip_blit_rect_2d(
    int32_t p_src_x,
    int32_t p_src_y,
    int32_t p_dst_x,
    int32_t p_dst_y,
    int32_t p_copy_w,
    int32_t p_copy_h,
    int32_t p_src_w,
    int32_t p_src_h,
    int32_t p_dst_w,
    int32_t p_dst_h
) noexcept {
    ImageBlitRect2DPOD out{p_src_x, p_src_y, p_dst_x, p_dst_y, p_copy_w, p_copy_h, 0, 0};
    if (out.width <= 0 || out.height <= 0) {
        out.width  = 0;
        out.height = 0;
        return out;
    }

    // Clip against destination origin and optional destination bounds
    if (out.dst_x < 0) {
        out.src_x += -out.dst_x;
        out.width -= -out.dst_x;
        out.dst_x = 0;
    }
    if (out.dst_y < 0) {
        out.src_y += -out.dst_y;
        out.height -= -out.dst_y;
        out.dst_y = 0;
    }
    if (p_dst_w > 0 && (out.dst_x + out.width) > p_dst_w) {
        out.width = p_dst_w - out.dst_x;
    }
    if (p_dst_h > 0 && (out.dst_y + out.height) > p_dst_h) {
        out.height = p_dst_h - out.dst_y;
    }
    if (out.width <= 0 || out.height <= 0) {
        out.width  = 0;
        out.height = 0;
        return out;
    }

    // Clip against source origin and optional source bounds
    if (out.src_x < 0) {
        out.dst_x += -out.src_x;
        out.width -= -out.src_x;
        out.src_x = 0;
    }
    if (out.src_y < 0) {
        out.dst_y += -out.src_y;
        out.height -= -out.src_y;
        out.src_y = 0;
    }
    if (p_src_w > 0 && (out.src_x + out.width) > p_src_w) {
        out.width = p_src_w - out.src_x;
    }
    if (p_src_h > 0 && (out.src_y + out.height) > p_src_h) {
        out.height = p_src_h - out.src_y;
    }
    if (out.width <= 0 || out.height <= 0) {
        out.width  = 0;
        out.height = 0;
    }
    return out;
}

} // namespace ideam::core
