#include "godot/images/images_task_registration.h"

#include "core/images/query_logic/image_gradient_magnitude_query_logic.h"
#include "core/images/transform_logic/image_bilateral_denoise_transform_logic.h"
#include "core/images/transform_logic/image_channel_extract_transform_logic.h"
#include "core/images/transform_logic/image_channel_pack_transform_logic.h"
#include "core/images/transform_logic/image_histogram_equalize_transform_logic.h"
#include "core/images/transform_logic/image_mipmap_downsample_transform_logic.h"
#include "core/images/transform_logic/image_morphological_filter_transform_logic.h"
#include "core/images/transform_logic/image_normal_from_heightmap_transform_logic.h"
#include "core/images/transform_logic/image_normalize_scalar_transform_logic.h"
#include "core/images/transform_logic/image_palette_lut_transform_logic.h"
#include "core/images/transform_logic/image_raw_export_transform_logic.h"
#include "core/images/transform_logic/image_raw_import_transform_logic.h"
#include "core/images/transform_logic/image_seamless_tile_blend_transform_logic.h"
#include "core/images/transform_logic/image_spatial2d_export_transform_logic.h"
#include "core/images/transform_logic/image_spatial2d_import_transform_logic.h"
#include "core/images/transform_logic/image_texture_2d_server_update_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_images_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ImageBilateralDenoiseTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::BILATERAL_DENOISE)
    );
    detail::populate_logic_ui_entry<ImageChannelExtractTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::CHANNEL_EXTRACT)
    );
    detail::populate_logic_ui_entry<ImageChannelPackTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::CHANNEL_PACK)
    );
    detail::populate_logic_ui_entry<ImageHistogramEqualizeTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::HISTOGRAM_EQUALIZE)
    );
    detail::populate_logic_ui_entry<ImageMipmapDownsampleTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::MIPMAP_DOWNSAMPLE)
    );
    detail::populate_logic_ui_entry<ImageMorphologicalFilterTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::MORPHOLOGICAL_FILTER)
    );
    detail::populate_logic_ui_entry<ImageNormalizeScalarTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::NORMALIZE_SCALAR)
    );
    detail::populate_logic_ui_entry<ImageNormalFromHeightmapTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::NORMAL_FROM_HEIGHTMAP)
    );
    detail::populate_logic_ui_entry<ImagePaletteLutTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::PALETTE_LUT)
    );
    detail::populate_logic_ui_entry<ImageRawExportTransformLogic>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::RAW_EXPORT)
    );
    detail::populate_logic_ui_entry<ImageRawImportTransformLogic>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::RAW_IMPORT)
    );
    detail::populate_logic_ui_entry<ImageSeamlessTileBlendTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::SEAMLESS_TILE_BLEND)
    );
    detail::populate_logic_ui_entry<ImageSpatial2DExportTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::SPATIAL_2D_EXPORT)
    );
    detail::populate_logic_ui_entry<ImageSpatial2DImportTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::SPATIAL_2D_IMPORT)
    );
    detail::populate_logic_ui_entry<ImageTexture2DServerUpdateTransformLogic<>>(
        r_out, static_cast<uint32_t>(ImagesTransformLogicId::TEXTURE_2D_SERVER_UPDATE)
    );
}

void generate_images_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ImageGradientMagnitudeQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(ImagesQueryLogicId::GRADIENT_MAGNITUDE)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_images_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<ImagesTransformLogicId>(p_logic_id)) {
        case ImagesTransformLogicId::BILATERAL_DENOISE:
            return detail::make_transform_task<ImageBilateralDenoiseTransformLogic<>>();
        case ImagesTransformLogicId::CHANNEL_EXTRACT:
            return detail::make_transform_task<ImageChannelExtractTransformLogic<>>();
        case ImagesTransformLogicId::CHANNEL_PACK:
            return detail::make_transform_task<ImageChannelPackTransformLogic<>>();
        case ImagesTransformLogicId::HISTOGRAM_EQUALIZE:
            return detail::make_transform_task<ImageHistogramEqualizeTransformLogic<>>();
        case ImagesTransformLogicId::MIPMAP_DOWNSAMPLE:
            return detail::make_transform_task<ImageMipmapDownsampleTransformLogic<>>();
        case ImagesTransformLogicId::MORPHOLOGICAL_FILTER:
            return detail::make_transform_task<ImageMorphologicalFilterTransformLogic<>>();
        case ImagesTransformLogicId::NORMALIZE_SCALAR:
            return detail::make_transform_task<ImageNormalizeScalarTransformLogic<>>();
        case ImagesTransformLogicId::NORMAL_FROM_HEIGHTMAP:
            return detail::make_transform_task<ImageNormalFromHeightmapTransformLogic<>>();
        case ImagesTransformLogicId::PALETTE_LUT:
            return detail::make_transform_task<ImagePaletteLutTransformLogic<>>();
        case ImagesTransformLogicId::RAW_EXPORT:
            return detail::make_transform_task<ImageRawExportTransformLogic>();
        case ImagesTransformLogicId::RAW_IMPORT:
            return detail::make_transform_task<ImageRawImportTransformLogic>();
        case ImagesTransformLogicId::SEAMLESS_TILE_BLEND:
            return detail::make_transform_task<ImageSeamlessTileBlendTransformLogic<>>();
        case ImagesTransformLogicId::SPATIAL_2D_EXPORT:
            return detail::make_transform_task<ImageSpatial2DExportTransformLogic<>>();
        case ImagesTransformLogicId::SPATIAL_2D_IMPORT:
            return detail::make_transform_task<ImageSpatial2DImportTransformLogic<>>();
        case ImagesTransformLogicId::TEXTURE_2D_SERVER_UPDATE:
            return detail::make_transform_task<ImageTexture2DServerUpdateTransformLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_images_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<ImagesQueryLogicId>(p_logic_id)) {
        case ImagesQueryLogicId::GRADIENT_MAGNITUDE:
            return detail::make_query_task<ImageGradientMagnitudeQueryLogic<>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_images_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_logic_id;
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;
    return nullptr;
}

} // namespace

void register_images_task_domain() {
    detail::register_spatial_task_domain(
        IMAGES_TASK_DOMAIN_NAME,
        "Image",
        IMAGES_TASK_MANIFEST_PATH,
        IMAGES_TASK_MANIFEST_VERSION,
        &generate_images_query_ui,
        &generate_images_transform_ui,
        nullptr,
        &create_images_transform_task,
        &create_images_query_task,
        &create_images_metadata_task
    );
}

void unregister_images_task_domain() {
    detail::unregister_spatial_task_domain(IMAGES_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
