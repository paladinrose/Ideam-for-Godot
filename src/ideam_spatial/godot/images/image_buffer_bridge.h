#pragma once

/**
 * @file image_buffer_bridge.h
 * @brief Shared Godot `Image` <-> DOD `PixelRGBA32FPOD` / `R32F` batch bridge for
 *        `ideam_spatial/godot/images/`.
 *
 * Exposes coarse `IDEAM_SPATIAL_API` C++ batch converters and static GDScript helpers for
 * heightmap-to-normal conversion, bilateral denoising, mathematical morphology, CLAHE histogram
 * equalization, toroidal seamless tile blending, mipmap downsampling, Sobel gradient extraction,
 * histogram statistics, and channel packing/extraction.
 *
 * @note Thread-safety: C++ helpers and static methods never mutate caller-supplied `Ref<Image>`
 *       instances in place; compressed or non-`FORMAT_RGBAF` inputs are duplicated before
 *       conversion, and new `Ref<Image>` outputs are returned.
 */

#include "export.h"
#include "core/images/image_common.h"

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Shared Godot `Image` bridge over Tier 1 `ideam_spatial/core/images/` DOD kernels.
 */
class IDEAM_SPATIAL_API ImageBufferBridge : public godot::RefCounted {
    GDCLASS(ImageBufferBridge, godot::RefCounted)

protected:
    static void _bind_methods();

public:
    ImageBufferBridge() = default;
    ~ImageBufferBridge() override = default;

    // ========================================================================
    // Coarse C++ Batch Conversion Entry Points
    // ========================================================================

    /**
     * @brief Converts a `godot::Image` into a contiguous `PixelRGBA32FPOD` vector without
     *        mutating the source `Image`.
     * @return `true` if `p_image` was valid and `r_out` was populated.
     */
    static bool image_to_rgba32f(
        const godot::Ref<godot::Image> &p_image,
        std::vector<core::PixelRGBA32FPOD> &r_out,
        int32_t &r_width,
        int32_t &r_height
    );

    /**
     * @brief Uploads a contiguous `PixelRGBA32FPOD` buffer into a new `FORMAT_RGBAF` `godot::Image`.
     */
    [[nodiscard]] static godot::Ref<godot::Image> rgba32f_to_image(
        const core::PixelRGBA32FPOD *p_pixels,
        int32_t p_width,
        int32_t p_height
    );

    /**
     * @brief Extracts a single float channel (`0=R, 1=G, 2=B, 3=A`) from a `godot::Image`
     *        into a contiguous `float` vector without mutating the source `Image`.
     */
    static bool image_to_r32f(
        const godot::Ref<godot::Image> &p_image,
        int32_t p_channel,
        std::vector<float> &r_out,
        int32_t &r_width,
        int32_t &r_height
    );

    /**
     * @brief Uploads a contiguous single-channel `float` buffer into a new `FORMAT_RF` `godot::Image`.
     */
    [[nodiscard]] static godot::Ref<godot::Image> r32f_to_image(
        const float *p_pixels,
        int32_t p_width,
        int32_t p_height
    );

    // ========================================================================
    // Godot-Bound Static Script Methods
    // ========================================================================

    /**
     * @brief Generates a tangent-space `FORMAT_RGBAF` normal map from a heightmap image.
     */
    [[nodiscard]] static godot::Ref<godot::Image> generate_normal_map(
        const godot::Ref<godot::Image> &p_heightmap,
        float p_bump_strength = 4.0f,
        int64_t p_kernel_mode = 0,
        bool p_wrap_seamless = true,
        bool p_invert_green_y = false
    );

    /**
     * @brief Applies edge-preserving bilateral spatial + range denoising to an image.
     */
    [[nodiscard]] static godot::Ref<godot::Image> bilateral_denoise(
        const godot::Ref<godot::Image> &p_source,
        int64_t p_kernel_radius = 2,
        float p_sigma_spatial = 2.0f,
        float p_sigma_range = 0.12f
    );

    /**
     * @brief Applies 2D mathematical morphology (`Erode`, `Dilate`, `Open`, `Close`, `Gradient`).
     */
    [[nodiscard]] static godot::Ref<godot::Image> morphological_filter(
        const godot::Ref<godot::Image> &p_source,
        int64_t p_operation_mode = 0,
        int64_t p_structuring_shape = 2,
        int64_t p_radius = 1
    );

    /**
     * @brief Equalizes Rec.709 luminance histogram (with optional CLAHE contrast limiting).
     */
    [[nodiscard]] static godot::Ref<godot::Image> histogram_equalize(
        const godot::Ref<godot::Image> &p_source,
        float p_blend_factor = 1.0f,
        float p_clahe_clip_limit = 0.0f
    );

    /**
     * @brief Applies toroidal raised-cosine border blending for seamless UV tiling.
     */
    [[nodiscard]] static godot::Ref<godot::Image> seamless_tile_blend(
        const godot::Ref<godot::Image> &p_source,
        float p_blend_margin_ratio = 0.2f,
        bool p_variance_preserving = false
    );

    /**
     * @brief Downsamples an image by 2x2 using Box, Lanczos-2, Max-Pooling, or Min-Pooling.
     */
    [[nodiscard]] static godot::Ref<godot::Image> downsample_mipmap(
        const godot::Ref<godot::Image> &p_source,
        int64_t p_filter_mode = 0
    );

    /**
     * @brief Computes a 3x3 Sobel luminance gradient magnitude `FORMAT_RF` image.
     */
    [[nodiscard]] static godot::Ref<godot::Image> compute_sobel_gradient_map(
        const godot::Ref<godot::Image> &p_source
    );

    /**
     * @brief Computes 256-bin Rec.709 luminance histogram statistics for an image.
     */
    [[nodiscard]] static godot::Dictionary compute_histogram_stats(
        const godot::Ref<godot::Image> &p_source
    );

    /**
     * @brief Extracts a single channel (`0=R, 1=G, 2=B, 3=A`) into a `FORMAT_RF` image.
     */
    [[nodiscard]] static godot::Ref<godot::Image> extract_channel(
        const godot::Ref<godot::Image> &p_source,
        int64_t p_channel = 0
    );

    /**
     * @brief Packs up to four scalar/color images' red channels into a `FORMAT_RGBAF` image.
     */
    [[nodiscard]] static godot::Ref<godot::Image> pack_rgba_channels(
        const godot::Ref<godot::Image> &p_red,
        const godot::Ref<godot::Image> &p_green,
        const godot::Ref<godot::Image> &p_blue,
        const godot::Ref<godot::Image> &p_alpha
    );
};

} // namespace ideam::godot_ext
