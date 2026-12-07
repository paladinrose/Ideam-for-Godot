#include "godot/images/image_buffer_bridge.h"

#include "core/images/image_ops.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>

#include <algorithm>
#include <array>
#include <cstring>

namespace ideam::godot_ext {

namespace {

godot::Ref<godot::Image> prepare_rgba32f_image(const godot::Ref<godot::Image> &p_image) {
    if (p_image.is_null() || p_image->is_empty()) {
        return {};
    }
    if (!p_image->is_compressed() && p_image->get_format() == godot::Image::FORMAT_RGBAF) {
        return p_image;
    }
    godot::Ref<godot::Image> dup = p_image->duplicate();
    if (dup.is_null() || dup->is_empty()) {
        return {};
    }
    if (dup->is_compressed()) {
        dup->decompress();
    }
    if (dup->get_format() != godot::Image::FORMAT_RGBAF) {
        dup->convert(godot::Image::FORMAT_RGBAF);
    }
    return dup;
}

void resolve_target_dimensions(
    const godot::Ref<godot::Image> &p_img,
    int32_t &r_w,
    int32_t &r_h
) {
    if (r_w > 0 && r_h > 0) {
        return;
    }
    if (p_img.is_valid() && !p_img->is_empty()) {
        r_w = p_img->get_width();
        r_h = p_img->get_height();
    }
}

void extract_matching_r_channel(
    const godot::Ref<godot::Image> &p_src,
    int32_t p_target_w,
    int32_t p_target_h,
    std::vector<float> &r_out
) {
    r_out.clear();
    if (p_src.is_null() || p_src->is_empty() || p_target_w <= 0 || p_target_h <= 0) {
        return;
    }
    godot::Ref<godot::Image> src = p_src;
    if (src->get_width() != p_target_w || src->get_height() != p_target_h) {
        godot::Ref<godot::Image> resized = p_src->duplicate();
        if (resized.is_null() || resized->is_empty()) {
            return;
        }
        if (resized->is_compressed()) {
            resized->decompress();
        }
        resized->resize(p_target_w, p_target_h, godot::Image::INTERPOLATE_BILINEAR);
        src = resized;
    }
    int32_t w = 0, h = 0;
    ImageBufferBridge::image_to_r32f(src, 0, r_out, w, h);
}

} // namespace

void ImageBufferBridge::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("generate_normal_map", "heightmap", "bump_strength", "kernel_mode", "wrap_seamless", "invert_green_y"),
        &ImageBufferBridge::generate_normal_map,
        DEFVAL(4.0f),
        DEFVAL(static_cast<int64_t>(0)),
        DEFVAL(true),
        DEFVAL(false)
    );
    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("bilateral_denoise", "source", "kernel_radius", "sigma_spatial", "sigma_range"),
        &ImageBufferBridge::bilateral_denoise,
        DEFVAL(static_cast<int64_t>(2)),
        DEFVAL(2.0f),
        DEFVAL(0.12f)
    );
    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("morphological_filter", "source", "operation_mode", "structuring_shape", "radius"),
        &ImageBufferBridge::morphological_filter,
        DEFVAL(static_cast<int64_t>(0)),
        DEFVAL(static_cast<int64_t>(2)),
        DEFVAL(static_cast<int64_t>(1))
    );
    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("histogram_equalize", "source", "blend_factor", "clahe_clip_limit"),
        &ImageBufferBridge::histogram_equalize,
        DEFVAL(1.0f),
        DEFVAL(0.0f)
    );
    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("seamless_tile_blend", "source", "blend_margin_ratio", "variance_preserving"),
        &ImageBufferBridge::seamless_tile_blend,
        DEFVAL(0.2f),
        DEFVAL(false)
    );
    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("downsample_mipmap", "source", "filter_mode"),
        &ImageBufferBridge::downsample_mipmap,
        DEFVAL(static_cast<int64_t>(0))
    );
    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("compute_sobel_gradient_map", "source"),
        &ImageBufferBridge::compute_sobel_gradient_map
    );
    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("compute_histogram_stats", "source"),
        &ImageBufferBridge::compute_histogram_stats
    );
    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("extract_channel", "source", "channel"),
        &ImageBufferBridge::extract_channel,
        DEFVAL(static_cast<int64_t>(0))
    );
    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("pack_rgba_channels", "red", "green", "blue", "alpha"),
        &ImageBufferBridge::pack_rgba_channels
    );

    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "KERNEL_SOBEL_3X3", static_cast<int64_t>(core::HeightmapGradientKernel::SOBEL_3X3));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "KERNEL_SCHARR_3X3", static_cast<int64_t>(core::HeightmapGradientKernel::SCHARR_3X3));

    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "MORPH_ERODE", static_cast<int64_t>(core::ImageMorphologicalOp::ERODE));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "MORPH_DILATE", static_cast<int64_t>(core::ImageMorphologicalOp::DILATE));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "MORPH_OPEN", static_cast<int64_t>(core::ImageMorphologicalOp::OPEN));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "MORPH_CLOSE", static_cast<int64_t>(core::ImageMorphologicalOp::CLOSE));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "MORPH_GRADIENT", static_cast<int64_t>(core::ImageMorphologicalOp::MORPHOLOGICAL_GRADIENT));

    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "SHAPE_BOX", static_cast<int64_t>(core::ImageStructuringShape::BOX));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "SHAPE_CROSS", static_cast<int64_t>(core::ImageStructuringShape::CROSS));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "SHAPE_DISK", static_cast<int64_t>(core::ImageStructuringShape::DISK));

    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "MIPMAP_BOX_2X2", static_cast<int64_t>(core::MipmapFilterMode::BOX_2X2));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "MIPMAP_LANCZOS_2", static_cast<int64_t>(core::MipmapFilterMode::LANCZOS_2));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "MIPMAP_MAX_POOLING", static_cast<int64_t>(core::MipmapFilterMode::MAX_POOLING));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "MIPMAP_MIN_POOLING", static_cast<int64_t>(core::MipmapFilterMode::MIN_POOLING));

    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "CHANNEL_RED", static_cast<int64_t>(core::ImageChannelIndex::RED));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "CHANNEL_GREEN", static_cast<int64_t>(core::ImageChannelIndex::GREEN));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "CHANNEL_BLUE", static_cast<int64_t>(core::ImageChannelIndex::BLUE));
    ClassDB::bind_integer_constant(get_class_static(), godot::StringName(), "CHANNEL_ALPHA", static_cast<int64_t>(core::ImageChannelIndex::ALPHA));
}

bool ImageBufferBridge::image_to_rgba32f(
    const godot::Ref<godot::Image> &p_image,
    std::vector<core::PixelRGBA32FPOD> &r_out,
    int32_t &r_width,
    int32_t &r_height
) {
    r_out.clear();
    r_width  = 0;
    r_height = 0;

    godot::Ref<godot::Image> img = prepare_rgba32f_image(p_image);
    if (img.is_null() || img->is_empty()) {
        return false;
    }

    const int32_t w          = img->get_width();
    const int32_t h          = img->get_height();
    const size_t pixel_count = static_cast<size_t>(w) * static_cast<size_t>(h);
    const size_t need_bytes  = pixel_count * sizeof(core::PixelRGBA32FPOD);
    if (w <= 0 || h <= 0) {
        return false;
    }

    godot::PackedByteArray data = img->get_data();
    if (static_cast<size_t>(data.size()) < need_bytes) {
        return false;
    }

    r_out.resize(pixel_count);
    std::memcpy(r_out.data(), data.ptr(), need_bytes);
    r_width  = w;
    r_height = h;
    return true;
}

godot::Ref<godot::Image> ImageBufferBridge::rgba32f_to_image(
    const core::PixelRGBA32FPOD *p_pixels,
    int32_t p_width,
    int32_t p_height
) {
    if (!p_pixels || p_width <= 0 || p_height <= 0) {
        return {};
    }

    const size_t pixel_count = static_cast<size_t>(p_width) * static_cast<size_t>(p_height);
    const size_t byte_count  = pixel_count * sizeof(core::PixelRGBA32FPOD);

    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(byte_count));
    std::memcpy(bytes.ptrw(), p_pixels, byte_count);
    return godot::Image::create_from_data(p_width, p_height, false, godot::Image::FORMAT_RGBAF, bytes);
}

bool ImageBufferBridge::image_to_r32f(
    const godot::Ref<godot::Image> &p_image,
    int32_t p_channel,
    std::vector<float> &r_out,
    int32_t &r_width,
    int32_t &r_height
) {
    r_out.clear();
    r_width  = 0;
    r_height = 0;
    if (p_image.is_null() || p_image->is_empty()) {
        return false;
    }

    const int32_t ch = std::clamp<int32_t>(p_channel, 0, 3);
    if (!p_image->is_compressed() && p_image->get_format() == godot::Image::FORMAT_RF && ch == 0) {
        const int32_t w          = p_image->get_width();
        const int32_t h          = p_image->get_height();
        const size_t pixel_count = static_cast<size_t>(w) * static_cast<size_t>(h);
        godot::PackedByteArray data = p_image->get_data();
        if (static_cast<size_t>(data.size()) < pixel_count * sizeof(float)) {
            return false;
        }
        r_out.resize(pixel_count);
        std::memcpy(r_out.data(), data.ptr(), pixel_count * sizeof(float));
        r_width  = w;
        r_height = h;
        return true;
    }

    std::vector<core::PixelRGBA32FPOD> rgba;
    if (!image_to_rgba32f(p_image, rgba, r_width, r_height)) {
        return false;
    }

    r_out.resize(rgba.size());
    for (size_t i = 0; i < rgba.size(); ++i) {
        const float *comp = &rgba[i].r;
        r_out[i]          = comp[ch];
    }
    return true;
}

godot::Ref<godot::Image> ImageBufferBridge::r32f_to_image(
    const float *p_pixels,
    int32_t p_width,
    int32_t p_height
) {
    if (!p_pixels || p_width <= 0 || p_height <= 0) {
        return {};
    }

    const size_t pixel_count = static_cast<size_t>(p_width) * static_cast<size_t>(p_height);
    const size_t byte_count  = pixel_count * sizeof(float);

    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(byte_count));
    std::memcpy(bytes.ptrw(), p_pixels, byte_count);
    return godot::Image::create_from_data(p_width, p_height, false, godot::Image::FORMAT_RF, bytes);
}

godot::Ref<godot::Image> ImageBufferBridge::generate_normal_map(
    const godot::Ref<godot::Image> &p_heightmap,
    float p_bump_strength,
    int64_t p_kernel_mode,
    bool p_wrap_seamless,
    bool p_invert_green_y
) {
    std::vector<float> heights;
    int32_t w = 0, h = 0;
    if (!image_to_r32f(p_heightmap, 0, heights, w, h) || w < 2 || h < 2) {
        return {};
    }

    std::vector<core::PixelRGBA32FPOD> normals(static_cast<size_t>(w) * static_cast<size_t>(h));
    const auto kernel = static_cast<core::HeightmapGradientKernel>(std::clamp<int64_t>(p_kernel_mode, 0, 1));
    core::images::compute_normal_from_heightmap_rgba32f(
        reinterpret_cast<const uint8_t *>(heights.data()),
        static_cast<uint32_t>(sizeof(float)),
        normals.data(),
        w, h,
        p_bump_strength,
        kernel,
        p_wrap_seamless,
        p_invert_green_y
    );
    return rgba32f_to_image(normals.data(), w, h);
}

godot::Ref<godot::Image> ImageBufferBridge::bilateral_denoise(
    const godot::Ref<godot::Image> &p_source,
    int64_t p_kernel_radius,
    float p_sigma_spatial,
    float p_sigma_range
) {
    std::vector<core::PixelRGBA32FPOD> src;
    int32_t w = 0, h = 0;
    if (!image_to_rgba32f(p_source, src, w, h)) {
        return {};
    }

    std::vector<core::PixelRGBA32FPOD> dst(src.size());
    core::images::bilateral_denoise_rgba32f(
        src.data(),
        dst.data(),
        nullptr,
        w, h,
        static_cast<int32_t>(std::clamp<int64_t>(p_kernel_radius, 1, 8)),
        p_sigma_spatial,
        p_sigma_range
    );
    return rgba32f_to_image(dst.data(), w, h);
}

godot::Ref<godot::Image> ImageBufferBridge::morphological_filter(
    const godot::Ref<godot::Image> &p_source,
    int64_t p_operation_mode,
    int64_t p_structuring_shape,
    int64_t p_radius
) {
    std::vector<core::PixelRGBA32FPOD> src;
    int32_t w = 0, h = 0;
    if (!image_to_rgba32f(p_source, src, w, h)) {
        return {};
    }

    std::vector<core::PixelRGBA32FPOD> dst(src.size());
    std::vector<core::PixelRGBA32FPOD> scratch_a(src.size());
    std::vector<core::PixelRGBA32FPOD> scratch_b(src.size());
    const auto op    = static_cast<core::ImageMorphologicalOp>(std::clamp<int64_t>(p_operation_mode, 0, 4));
    const auto shape = static_cast<core::ImageStructuringShape>(std::clamp<int64_t>(p_structuring_shape, 0, 2));

    core::images::morphological_filter_rgba32f(
        src.data(),
        dst.data(),
        scratch_a.data(),
        scratch_b.data(),
        w, h,
        static_cast<int32_t>(std::clamp<int64_t>(p_radius, 1, 16)),
        op,
        shape
    );
    return rgba32f_to_image(dst.data(), w, h);
}

godot::Ref<godot::Image> ImageBufferBridge::histogram_equalize(
    const godot::Ref<godot::Image> &p_source,
    float p_blend_factor,
    float p_clahe_clip_limit
) {
    std::vector<core::PixelRGBA32FPOD> pixels;
    int32_t w = 0, h = 0;
    if (!image_to_rgba32f(p_source, pixels, w, h)) {
        return {};
    }

    std::array<uint32_t, 256> bins{};
    std::array<float, 256> cdf{};
    core::images::equalize_histogram_rgba32f(
        reinterpret_cast<uint8_t *>(pixels.data()),
        static_cast<uint32_t>(sizeof(core::PixelRGBA32FPOD)),
        static_cast<int64_t>(pixels.size()),
        p_blend_factor,
        p_clahe_clip_limit,
        bins.data(),
        cdf.data()
    );
    return rgba32f_to_image(pixels.data(), w, h);
}

godot::Ref<godot::Image> ImageBufferBridge::seamless_tile_blend(
    const godot::Ref<godot::Image> &p_source,
    float p_blend_margin_ratio,
    bool p_variance_preserving
) {
    std::vector<core::PixelRGBA32FPOD> pixels;
    int32_t w = 0, h = 0;
    if (!image_to_rgba32f(p_source, pixels, w, h) || w < 2 || h < 2) {
        return {};
    }

    std::vector<core::PixelRGBA32FPOD> scratch(pixels.size());
    core::images::seamless_tile_blend_rgba32f(
        pixels.data(),
        scratch.data(),
        w, h,
        p_blend_margin_ratio,
        p_variance_preserving
    );
    return rgba32f_to_image(pixels.data(), w, h);
}

godot::Ref<godot::Image> ImageBufferBridge::downsample_mipmap(
    const godot::Ref<godot::Image> &p_source,
    int64_t p_filter_mode
) {
    std::vector<core::PixelRGBA32FPOD> src;
    int32_t sw = 0, sh = 0;
    if (!image_to_rgba32f(p_source, src, sw, sh) || sw < 2 || sh < 2) {
        return {};
    }

    const int32_t dw = std::max<int32_t>(1, sw / 2);
    const int32_t dh = std::max<int32_t>(1, sh / 2);
    std::vector<core::PixelRGBA32FPOD> dst(static_cast<size_t>(dw) * static_cast<size_t>(dh));
    const auto mode = static_cast<core::MipmapFilterMode>(std::clamp<int64_t>(p_filter_mode, 0, 3));

    core::images::mipmap_downsample_rgba32f(src.data(), dst.data(), sw, sh, mode);
    return rgba32f_to_image(dst.data(), dw, dh);
}

godot::Ref<godot::Image> ImageBufferBridge::compute_sobel_gradient_map(
    const godot::Ref<godot::Image> &p_source
) {
    std::vector<core::PixelRGBA32FPOD> src;
    int32_t w = 0, h = 0;
    if (!image_to_rgba32f(p_source, src, w, h) || w < 2 || h < 2) {
        return {};
    }

    std::vector<float> mag(static_cast<size_t>(w) * static_cast<size_t>(h));
    core::images::compute_sobel_gradient_magnitude_r32f(
        reinterpret_cast<const uint8_t *>(src.data()),
        static_cast<uint32_t>(sizeof(core::PixelRGBA32FPOD)),
        true,
        mag.data(),
        w, h
    );
    return r32f_to_image(mag.data(), w, h);
}

godot::Dictionary ImageBufferBridge::compute_histogram_stats(
    const godot::Ref<godot::Image> &p_source
) {
    godot::Dictionary out;
    std::vector<core::PixelRGBA32FPOD> src;
    int32_t w = 0, h = 0;
    if (!image_to_rgba32f(p_source, src, w, h)) {
        return out;
    }

    std::array<uint32_t, 256> bins{};
    const core::ImageHistogramStatsPOD stats = core::images::compute_histogram_stats_rgba32f(
        src.data(),
        static_cast<int64_t>(src.size()),
        bins.data()
    );

    godot::PackedInt32Array gd_bins;
    gd_bins.resize(256);
    for (int i = 0; i < 256; ++i) {
        gd_bins.set(i, static_cast<int32_t>(bins[static_cast<size_t>(i)]));
    }

    out["min_luma"]       = stats.min_luma;
    out["max_luma"]       = stats.max_luma;
    out["mean_luma"]      = stats.mean_luma;
    out["std_dev_luma"]   = stats.std_dev_luma;
    out["pixel_count"]    = static_cast<int64_t>(stats.pixel_count);
    out["peak_bin"]       = static_cast<int64_t>(stats.peak_bin);
    out["peak_bin_count"] = static_cast<int64_t>(stats.peak_bin_count);
    out["p05_luma"]       = stats.p05_luma;
    out["p50_luma"]       = stats.p50_luma;
    out["p95_luma"]       = stats.p95_luma;
    out["non_zero_bins"]  = static_cast<int64_t>(stats.non_zero_bins);
    out["bins"]           = gd_bins;
    return out;
}

godot::Ref<godot::Image> ImageBufferBridge::extract_channel(
    const godot::Ref<godot::Image> &p_source,
    int64_t p_channel
) {
    std::vector<float> ch_data;
    int32_t w = 0, h = 0;
    if (!image_to_r32f(p_source, static_cast<int32_t>(p_channel), ch_data, w, h)) {
        return {};
    }
    return r32f_to_image(ch_data.data(), w, h);
}

godot::Ref<godot::Image> ImageBufferBridge::pack_rgba_channels(
    const godot::Ref<godot::Image> &p_red,
    const godot::Ref<godot::Image> &p_green,
    const godot::Ref<godot::Image> &p_blue,
    const godot::Ref<godot::Image> &p_alpha
) {
    int32_t w = 0, h = 0;
    resolve_target_dimensions(p_red, w, h);
    resolve_target_dimensions(p_green, w, h);
    resolve_target_dimensions(p_blue, w, h);
    resolve_target_dimensions(p_alpha, w, h);
    if (w <= 0 || h <= 0) {
        return {};
    }

    std::vector<float> r_ch, g_ch, b_ch, a_ch;
    extract_matching_r_channel(p_red, w, h, r_ch);
    extract_matching_r_channel(p_green, w, h, g_ch);
    extract_matching_r_channel(p_blue, w, h, b_ch);
    extract_matching_r_channel(p_alpha, w, h, a_ch);

    const size_t total = static_cast<size_t>(w) * static_cast<size_t>(h);
    std::vector<core::PixelRGBA32FPOD> out(total);
    for (size_t i = 0; i < total; ++i) {
        out[i] = core::PixelRGBA32FPOD{
            (i < r_ch.size()) ? r_ch[i] : 0.0f,
            (i < g_ch.size()) ? g_ch[i] : 0.0f,
            (i < b_ch.size()) ? b_ch[i] : 0.0f,
            (i < a_ch.size()) ? a_ch[i] : 1.0f
        };
    }
    return rgba32f_to_image(out.data(), w, h);
}

} // namespace ideam::godot_ext
