#pragma once

/**
 * @file image_ops.h
 * @brief Coarse `IDEAM_SPATIAL_API` batch image-processing kernels for `ideam_spatial/core/images/`.
 *
 * Pure C++26 DOD implementation with zero `godot_cpp` includes and zero inner-loop heap
 * allocations. Callers supply contiguous input/output buffers and caller-owned transient
 * scratch buffers when filtering in place.
 *
 * @note Alignment & Thread-Safety:
 *       - Base RGBA32F entry points accept `float *` (`4` floats per pixel: `r, g, b, a`)
 *         so both 16-byte-aligned `PixelRGBA32FPOD` arrays and 4-byte-aligned `godot::Color`
 *         arrays pass without pointer-alignment undefined behavior.
 *       - Inline `PixelRGBA32FPOD *` overloads forward `&p_pixels[0].r` safely.
 *       - All kernels are stateless and thread-safe on disjoint output/scratch spans.
 */

#include "export.h"
#include "core/images/image_common.h"

#include <cstdint>

namespace ideam::core::images {

/**
 * @brief Evaluates 3x3 Sobel or Scharr heightmap gradients and writes tangent-space RGBA normals
 *        `((nx*0.5+0.5, ny*0.5+0.5, nz*0.5+0.5, clamp(h,0,1)))` into `p_out_normals_rgba`.
 * @param p_height_bytes Base pointer to source heightmap floats (strided by `p_height_stride`).
 * @param p_height_stride Byte stride between consecutive heightmap pixels (`>= sizeof(float)`).
 * @param p_out_normals_rgba Destination float buffer (`width * height * 4` floats, or strided via `p_out_stride`).
 * @param p_out_stride Byte stride between consecutive output RGBA pixels (`>= 16` bytes).
 * @param p_width Image width in pixels (`>= 2`).
 * @param p_height Image height in pixels (`>= 2`).
 * @param p_bump_strength Gradient elevation multiplier (`>= 0`).
 * @param p_kernel Gradient kernel (`SOBEL_3X3` or `SCHARR_3X3`).
 * @param p_wrap_seamless Wrap borders toroidally when `true`; clamp otherwise.
 * @param p_invert_green_y Flip normal Y sign (DirectX vs OpenGL convention).
 */
IDEAM_SPATIAL_API void compute_normal_from_heightmap_rgba32f(
    const uint8_t *p_height_bytes,
    uint32_t p_height_stride,
    uint8_t *p_out_normals_bytes,
    uint32_t p_out_stride,
    int32_t p_width,
    int32_t p_height,
    float p_bump_strength,
    HeightmapGradientKernel p_kernel,
    bool p_wrap_seamless,
    bool p_invert_green_y
) noexcept;

/**
 * @brief Evaluates 3x3 Sobel or Scharr heightmap gradients and writes `nz * 0.5 + 0.5`
 *        into a strided single-channel float buffer.
 */
IDEAM_SPATIAL_API void compute_normal_from_heightmap_r32f(
    const uint8_t *p_height_bytes,
    uint32_t p_height_stride,
    uint8_t *p_out_nz_bytes,
    uint32_t p_out_stride,
    int32_t p_width,
    int32_t p_height,
    float p_bump_strength,
    HeightmapGradientKernel p_kernel,
    bool p_wrap_seamless,
    bool p_invert_green_y
) noexcept;

/**
 * @brief Edge-preserving bilateral Gaussian filter over contiguous RGBA32F pixels (`4` floats/pixel).
 * @param p_scratch Optional caller-owned scratch (`>= width * height * 4` floats); required when `p_src == p_dst`.
 */
IDEAM_SPATIAL_API void bilateral_denoise_rgba32f(
    const float *p_src_rgba,
    float *p_dst_rgba,
    float *p_scratch_rgba,
    int32_t p_width,
    int32_t p_height,
    int32_t p_radius,
    float p_sigma_spatial,
    float p_sigma_range
) noexcept;

/**
 * @brief Edge-preserving bilateral Gaussian filter over contiguous R32F scalar pixels.
 */
IDEAM_SPATIAL_API void bilateral_denoise_r32f(
    const float *p_src,
    float *p_dst,
    float *p_scratch,
    int32_t p_width,
    int32_t p_height,
    int32_t p_radius,
    float p_sigma_spatial,
    float p_sigma_range
) noexcept;

/**
 * @brief Mathematical morphology over contiguous RGBA32F pixels (`4` floats/pixel).
 * @param p_scratch_a Caller-owned scratch buffer (`>= width * height * 4` floats).
 * @param p_scratch_b Second caller-owned scratch buffer (`>= width * height * 4` floats) for gradient ops.
 */
IDEAM_SPATIAL_API void morphological_filter_rgba32f(
    const float *p_src_rgba,
    float *p_dst_rgba,
    float *p_scratch_a_rgba,
    float *p_scratch_b_rgba,
    int32_t p_width,
    int32_t p_height,
    int32_t p_radius,
    ImageMorphologicalOp p_op,
    ImageStructuringShape p_shape
) noexcept;

/**
 * @brief Mathematical morphology over contiguous R32F scalar pixels.
 */
IDEAM_SPATIAL_API void morphological_filter_r32f(
    const float *p_src,
    float *p_dst,
    float *p_scratch_a,
    float *p_scratch_b,
    int32_t p_width,
    int32_t p_height,
    int32_t p_radius,
    ImageMorphologicalOp p_op,
    ImageStructuringShape p_shape
) noexcept;

/**
 * @brief Applies optional CLAHE bin clipping and builds a normalized 256-entry CDF LUT from `p_bins_256`.
 */
IDEAM_SPATIAL_API void build_histogram_cdf_lut(
    uint32_t *p_bins_256,
    float *p_cdf_lut_256,
    uint64_t p_pixel_count,
    float p_clahe_clip_limit
) noexcept;

/**
 * @brief In-place Rec.709 luminance histogram equalization (with optional CLAHE) over strided RGBA32F pixels.
 * @param p_bins_256 Caller-owned 256-entry histogram bin buffer.
 * @param p_cdf_lut_256 Caller-owned 256-entry normalized CDF lookup buffer.
 */
IDEAM_SPATIAL_API void equalize_histogram_rgba32f(
    uint8_t *p_pixels_bytes,
    uint32_t p_stride,
    int64_t p_pixel_count,
    float p_blend_factor,
    float p_clahe_clip_limit,
    uint32_t *p_bins_256,
    float *p_cdf_lut_256
) noexcept;

/**
 * @brief In-place histogram equalization (with optional CLAHE) over strided R32F scalar pixels.
 */
IDEAM_SPATIAL_API void equalize_histogram_r32f(
    uint8_t *p_pixels_bytes,
    uint32_t p_stride,
    int64_t p_pixel_count,
    float p_blend_factor,
    float p_clahe_clip_limit,
    uint32_t *p_bins_256,
    float *p_cdf_lut_256
) noexcept;

/**
 * @brief Computes Rec.709 luminance statistics and optional 256-bin histogram from contiguous RGBA32F pixels.
 * @param p_out_bins_256 Optional caller-owned 256-entry histogram output (may be `nullptr`).
 */
[[nodiscard]] IDEAM_SPATIAL_API ImageHistogramStatsPOD compute_histogram_stats_rgba32f(
    const float *p_pixels_rgba,
    int64_t p_pixel_count,
    uint32_t *p_out_bins_256 = nullptr
) noexcept;

/**
 * @brief Toroidal border crossfade blend over contiguous RGBA32F pixels (`4` floats/pixel).
 * @param p_scratch_rgba Caller-owned scratch copy buffer (`>= width * height * 4` floats).
 */
IDEAM_SPATIAL_API void seamless_tile_blend_rgba32f(
    float *p_pixels_rgba,
    float *p_scratch_rgba,
    int32_t p_width,
    int32_t p_height,
    float p_margin_ratio,
    bool p_variance_preserving
) noexcept;

/**
 * @brief Toroidal border crossfade blend over contiguous R32F scalar pixels.
 */
IDEAM_SPATIAL_API void seamless_tile_blend_r32f(
    float *p_pixels,
    float *p_scratch,
    int32_t p_width,
    int32_t p_height,
    float p_margin_ratio,
    bool p_variance_preserving
) noexcept;

/**
 * @brief Hierarchical 2x2 mipmap downsample over contiguous RGBA32F pixels (`4` floats/pixel).
 */
IDEAM_SPATIAL_API void mipmap_downsample_rgba32f(
    const float *p_src_rgba,
    float *p_dst_rgba,
    int32_t p_src_width,
    int32_t p_src_height,
    MipmapFilterMode p_filter_mode
) noexcept;

/**
 * @brief Hierarchical 2x2 mipmap downsample over contiguous R32F scalar pixels.
 */
IDEAM_SPATIAL_API void mipmap_downsample_r32f(
    const float *p_src,
    float *p_dst,
    int32_t p_src_width,
    int32_t p_src_height,
    MipmapFilterMode p_filter_mode
) noexcept;

/**
 * @brief Computes 3x3 Sobel gradient magnitude `sqrt(Gx^2 + Gy^2)` from a strided RGBA32F or R32F image.
 */
IDEAM_SPATIAL_API void compute_sobel_gradient_magnitude_r32f(
    const uint8_t *p_src_bytes,
    uint32_t p_src_stride,
    bool p_is_rgba32f,
    float *p_out_mag,
    int32_t p_width,
    int32_t p_height
) noexcept;

// ============================================================================
// Inline `PixelRGBA32FPOD` Convenience Overloads
// ============================================================================

inline void compute_normal_from_heightmap_rgba32f(
    const uint8_t *p_height_bytes,
    uint32_t p_height_stride,
    PixelRGBA32FPOD *p_out_normals,
    int32_t p_width,
    int32_t p_height,
    float p_bump_strength,
    HeightmapGradientKernel p_kernel,
    bool p_wrap_seamless,
    bool p_invert_green_y
) noexcept {
    compute_normal_from_heightmap_rgba32f(
        p_height_bytes,
        p_height_stride,
        reinterpret_cast<uint8_t *>(p_out_normals),
        static_cast<uint32_t>(sizeof(PixelRGBA32FPOD)),
        p_width,
        p_height,
        p_bump_strength,
        p_kernel,
        p_wrap_seamless,
        p_invert_green_y
    );
}

inline void bilateral_denoise_rgba32f(
    const PixelRGBA32FPOD *p_src,
    PixelRGBA32FPOD *p_dst,
    PixelRGBA32FPOD *p_scratch,
    int32_t p_width,
    int32_t p_height,
    int32_t p_radius,
    float p_sigma_spatial,
    float p_sigma_range
) noexcept {
    bilateral_denoise_rgba32f(
        p_src ? &p_src[0].r : nullptr,
        p_dst ? &p_dst[0].r : nullptr,
        p_scratch ? &p_scratch[0].r : nullptr,
        p_width,
        p_height,
        p_radius,
        p_sigma_spatial,
        p_sigma_range
    );
}

inline void morphological_filter_rgba32f(
    const PixelRGBA32FPOD *p_src,
    PixelRGBA32FPOD *p_dst,
    PixelRGBA32FPOD *p_scratch_a,
    PixelRGBA32FPOD *p_scratch_b,
    int32_t p_width,
    int32_t p_height,
    int32_t p_radius,
    ImageMorphologicalOp p_op,
    ImageStructuringShape p_shape
) noexcept {
    morphological_filter_rgba32f(
        p_src ? &p_src[0].r : nullptr,
        p_dst ? &p_dst[0].r : nullptr,
        p_scratch_a ? &p_scratch_a[0].r : nullptr,
        p_scratch_b ? &p_scratch_b[0].r : nullptr,
        p_width,
        p_height,
        p_radius,
        p_op,
        p_shape
    );
}

[[nodiscard]] inline ImageHistogramStatsPOD compute_histogram_stats_rgba32f(
    const PixelRGBA32FPOD *p_pixels,
    int64_t p_pixel_count,
    uint32_t *p_out_bins_256 = nullptr
) noexcept {
    return compute_histogram_stats_rgba32f(
        p_pixels ? &p_pixels[0].r : nullptr,
        p_pixel_count,
        p_out_bins_256
    );
}

inline void seamless_tile_blend_rgba32f(
    PixelRGBA32FPOD *p_pixels,
    PixelRGBA32FPOD *p_scratch,
    int32_t p_width,
    int32_t p_height,
    float p_margin_ratio,
    bool p_variance_preserving
) noexcept {
    seamless_tile_blend_rgba32f(
        p_pixels ? &p_pixels[0].r : nullptr,
        p_scratch ? &p_scratch[0].r : nullptr,
        p_width,
        p_height,
        p_margin_ratio,
        p_variance_preserving
    );
}

inline void mipmap_downsample_rgba32f(
    const PixelRGBA32FPOD *p_src,
    PixelRGBA32FPOD *p_dst,
    int32_t p_src_width,
    int32_t p_src_height,
    MipmapFilterMode p_filter_mode
) noexcept {
    mipmap_downsample_rgba32f(
        p_src ? &p_src[0].r : nullptr,
        p_dst ? &p_dst[0].r : nullptr,
        p_src_width,
        p_src_height,
        p_filter_mode
    );
}

} // namespace ideam::core::images
