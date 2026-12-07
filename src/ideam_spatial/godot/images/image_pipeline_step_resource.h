#pragma once

/**
 * @file image_pipeline_step_resource.h
 * @brief Serializable single filter/transform step resource (`ImagePipelineStepResource`)
 *        for `ImageProcessingAssetResource` and `ImageProcessorWorkspace`.
 *
 * Wraps `ImageBufferBridge` operations (`NormalFromHeightmap`, `BilateralDenoise`,
 * `MorphologicalFilter`, `HistogramEqualize`, `SeamlessTileBlend`, `MipmapDownsample`,
 * `SobelGradient`, `ExtractChannel`) as serializable Godot `Resource` nodes.
 *
 * @note Thread-safety: `ImagePipelineStepResource` is a Godot `Resource`; property edits and
 *       `apply_to_image()` calls must occur on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Serializable image processing step executed by `ImageProcessingAssetResource`.
 */
class IDEAM_SPATIAL_API ImagePipelineStepResource : public godot::Resource {
    GDCLASS(ImagePipelineStepResource, godot::Resource)

public:
    /**
     * @brief Supported image processing operations backed by `ImageBufferBridge`.
     */
    enum OperationType : int32_t {
        OP_NORMAL_FROM_HEIGHTMAP = 0, ///< 3x3 Sobel/Scharr heightmap-to-normal conversion.
        OP_BILATERAL_DENOISE     = 1, ///< Edge-preserving bilateral spatial + range filter.
        OP_MORPHOLOGICAL_FILTER  = 2, ///< Mathematical morphology (erode, dilate, open, close, gradient).
        OP_HISTOGRAM_EQUALIZE    = 3, ///< Rec.709 luminance histogram equalization (with optional CLAHE).
        OP_SEAMLESS_TILE_BLEND   = 4, ///< Toroidal raised-cosine border crossfade for UV tiling.
        OP_MIPMAP_DOWNSAMPLE     = 5, ///< Hierarchical 2x2 downsample (Box, Lanczos-2, Max, Min).
        OP_SOBEL_GRADIENT        = 6, ///< 3x3 Sobel luminance gradient magnitude map (`FORMAT_RF`).
        OP_EXTRACT_CHANNEL       = 7  ///< Single-channel extraction (`0=R, 1=G, 2=B, 3=A`, `FORMAT_RF`).
    };

private:
    OperationType operation_type_ = OP_BILATERAL_DENOISE;
    bool enabled_                 = true;
    godot::String step_name_;
    godot::Dictionary parameters_;

protected:
    static void _bind_methods();

public:
    ImagePipelineStepResource();
    ~ImagePipelineStepResource() override = default;

    /** @brief Sets the image operation performed by this step. */
    void set_operation_type(OperationType p_op);
    /** @brief Returns the image operation performed by this step. */
    [[nodiscard]] OperationType get_operation_type() const noexcept { return operation_type_; }

    /** @brief Enables or bypasses this step during pipeline evaluation. */
    void set_enabled(bool p_enabled);
    /** @brief Returns `true` when this step is enabled. */
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    /** @brief Sets an optional custom display label for this step. */
    void set_step_name(const godot::String &p_name);
    /** @brief Returns the display label (or canonical operation display name when empty). */
    [[nodiscard]] godot::String get_step_name() const;

    /** @brief Replaces the operation parameter dictionary for this step. */
    void set_parameters(const godot::Dictionary &p_params);
    /** @brief Returns the operation parameter dictionary for this step. */
    [[nodiscard]] godot::Dictionary get_parameters() const { return parameters_; }

    /** @brief Resets `parameters` to canonical defaults for the current `operation_type`. */
    void reset_default_parameters();

    /**
     * @brief Applies this step to `p_input` and returns the resulting `Image`
     *        (returns `p_input` unchanged when disabled).
     */
    [[nodiscard]] godot::Ref<godot::Image> apply_to_image(const godot::Ref<godot::Image> &p_input) const;

    /** @brief Returns a human-readable display name for `p_op`. */
    [[nodiscard]] static godot::String get_operation_display_name(OperationType p_op);

    /** @brief Returns a newly constructed default parameter `Dictionary` for `p_op`. */
    [[nodiscard]] static godot::Dictionary get_default_parameters_for_operation(OperationType p_op);
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ImagePipelineStepResource::OperationType);
