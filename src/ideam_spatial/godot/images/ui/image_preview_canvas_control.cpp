#include "godot/images/ui/image_preview_canvas_control.h"

#include "core/images/image_common.h"
#include "godot/images/image_buffer_bridge.h"

#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/h_separator.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/rect2i.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#include <algorithm>
#include <vector>

namespace ideam::godot_ext {

void ImagePreviewCanvasControl::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(
        D_METHOD("set_preview_images", "processed", "source"),
        &ImagePreviewCanvasControl::set_preview_images,
        DEFVAL(Ref<Image>())
    );
    ClassDB::bind_method(D_METHOD("get_processed_image"), &ImagePreviewCanvasControl::get_processed_image);
    ClassDB::bind_method(D_METHOD("get_source_image"), &ImagePreviewCanvasControl::get_source_image);

    ClassDB::bind_method(D_METHOD("set_channel_view_mode", "mode"), &ImagePreviewCanvasControl::set_channel_view_mode);
    ClassDB::bind_method(D_METHOD("get_channel_view_mode"), &ImagePreviewCanvasControl::get_channel_view_mode);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "channel_view_mode", PROPERTY_HINT_ENUM, "RGBA:0,Red:1,Green:2,Blue:3,Alpha:4,Luma:5,Sobel Edge:6"),
        "set_channel_view_mode",
        "get_channel_view_mode"
    );

    ClassDB::bind_method(D_METHOD("set_tile_preview_enabled", "enabled"), &ImagePreviewCanvasControl::set_tile_preview_enabled);
    ClassDB::bind_method(D_METHOD("is_tile_preview_enabled"), &ImagePreviewCanvasControl::is_tile_preview_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "tile_preview_enabled"), "set_tile_preview_enabled", "is_tile_preview_enabled");

    ClassDB::bind_method(D_METHOD("set_compare_source_enabled", "enabled"), &ImagePreviewCanvasControl::set_compare_source_enabled);
    ClassDB::bind_method(D_METHOD("is_compare_source_enabled"), &ImagePreviewCanvasControl::is_compare_source_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "compare_source_enabled"), "set_compare_source_enabled", "is_compare_source_enabled");

    ClassDB::bind_method(D_METHOD("refresh_preview"), &ImagePreviewCanvasControl::refresh_preview);

    ClassDB::bind_method(D_METHOD("_on_asset_pipeline_changed"), &ImagePreviewCanvasControl::_on_asset_pipeline_changed);
    ClassDB::bind_method(D_METHOD("_on_channel_selected", "index"), &ImagePreviewCanvasControl::_on_channel_selected);
    ClassDB::bind_method(D_METHOD("_on_tile_2x2_toggled", "pressed"), &ImagePreviewCanvasControl::_on_tile_2x2_toggled);
    ClassDB::bind_method(D_METHOD("_on_compare_source_toggled", "pressed"), &ImagePreviewCanvasControl::_on_compare_source_toggled);
    ClassDB::bind_method(D_METHOD("_on_zoom_selected", "index"), &ImagePreviewCanvasControl::_on_zoom_selected);
    ClassDB::bind_method(D_METHOD("_on_histogram_draw"), &ImagePreviewCanvasControl::_on_histogram_draw);

    ADD_SIGNAL(MethodInfo("preview_updated"));

    BIND_ENUM_CONSTANT(VIEW_RGBA);
    BIND_ENUM_CONSTANT(VIEW_RED);
    BIND_ENUM_CONSTANT(VIEW_GREEN);
    BIND_ENUM_CONSTANT(VIEW_BLUE);
    BIND_ENUM_CONSTANT(VIEW_ALPHA);
    BIND_ENUM_CONSTANT(VIEW_LUMA);
    BIND_ENUM_CONSTANT(VIEW_SOBEL_EDGE);
}

ImagePreviewCanvasControl::~ImagePreviewCanvasControl() {
    _disconnect_asset();
}

void ImagePreviewCanvasControl::_disconnect_asset() {
    if (bound_asset_.is_valid()) {
        const godot::Callable cb(this, "_on_asset_pipeline_changed");
        if (bound_asset_->is_connected("pipeline_changed", cb)) {
            bound_asset_->disconnect("pipeline_changed", cb);
        }
    }
}

void ImagePreviewCanvasControl::_ready() {
    _build_ui();
    refresh_preview();
}

void ImagePreviewCanvasControl::_build_ui() {
    if (ui_built_) {
        return;
    }
    ui_built_ = true;

    set_h_size_flags(SIZE_EXPAND_FILL);
    set_v_size_flags(SIZE_EXPAND_FILL);
    add_theme_constant_override("separation", 6);

    auto *toolbar = memnew(godot::HBoxContainer);
    toolbar->add_theme_constant_override("separation", 8);
    add_child(toolbar);

    auto *ch_lbl = memnew(godot::Label);
    ch_lbl->set_text("Channel:");
    toolbar->add_child(ch_lbl);

    channel_opt_ = memnew(godot::OptionButton);
    channel_opt_->add_item("RGBA", VIEW_RGBA);
    channel_opt_->add_item("Red", VIEW_RED);
    channel_opt_->add_item("Green", VIEW_GREEN);
    channel_opt_->add_item("Blue", VIEW_BLUE);
    channel_opt_->add_item("Alpha", VIEW_ALPHA);
    channel_opt_->add_item("Rec.709 Luma", VIEW_LUMA);
    channel_opt_->add_item("Sobel Edges", VIEW_SOBEL_EDGE);
    domain_tool::stamp_ui_selector(channel_opt_, "images.preview.channel");
    channel_opt_->connect("item_selected", godot::Callable(this, "_on_channel_selected"));
    toolbar->add_child(channel_opt_);

    tile_2x2_chk_ = memnew(godot::CheckBox);
    tile_2x2_chk_->set_text("2x2 Tile Preview");
    tile_2x2_chk_->set_tooltip_text("Composite a 2x2 tiled grid to inspect seamless UV borders");
    domain_tool::stamp_ui_selector(tile_2x2_chk_, "images.preview.tile_2x2");
    tile_2x2_chk_->connect("toggled", godot::Callable(this, "_on_tile_2x2_toggled"));
    toolbar->add_child(tile_2x2_chk_);

    compare_source_chk_ = memnew(godot::CheckBox);
    compare_source_chk_->set_text("Compare Source");
    compare_source_chk_->set_tooltip_text("Toggle between processed output and raw source input");
    domain_tool::stamp_ui_selector(compare_source_chk_, "images.preview.compare");
    compare_source_chk_->connect("toggled", godot::Callable(this, "_on_compare_source_toggled"));
    toolbar->add_child(compare_source_chk_);

    zoom_opt_ = memnew(godot::OptionButton);
    zoom_opt_->add_item("Fit", 0);
    zoom_opt_->add_item("100%", 1);
    zoom_opt_->add_item("200%", 2);
    zoom_opt_->connect("item_selected", godot::Callable(this, "_on_zoom_selected"));
    toolbar->add_child(zoom_opt_);

    preview_scroll_ = memnew(godot::ScrollContainer);
    preview_scroll_->set_h_size_flags(SIZE_EXPAND_FILL);
    preview_scroll_->set_v_size_flags(SIZE_EXPAND_FILL);
    preview_scroll_->set_custom_minimum_size(godot::Vector2(280.0f, 220.0f));
    add_child(preview_scroll_);

    preview_rect_ = memnew(godot::TextureRect);
    preview_rect_->set_h_size_flags(SIZE_EXPAND_FILL);
    preview_rect_->set_v_size_flags(SIZE_EXPAND_FILL);
    preview_rect_->set_expand_mode(godot::TextureRect::EXPAND_IGNORE_SIZE);
    preview_rect_->set_stretch_mode(godot::TextureRect::STRETCH_KEEP_ASPECT_CENTERED);
    preview_rect_->set_texture_filter(godot::CanvasItem::TEXTURE_FILTER_LINEAR);
    preview_scroll_->add_child(preview_rect_);

    add_child(memnew(godot::HSeparator));

    histogram_draw_ctrl_ = memnew(godot::Control);
    histogram_draw_ctrl_->set_custom_minimum_size(godot::Vector2(256.0f, 68.0f));
    histogram_draw_ctrl_->set_h_size_flags(SIZE_EXPAND_FILL);
    domain_tool::stamp_ui_selector(histogram_draw_ctrl_, "images.preview.histogram");
    histogram_draw_ctrl_->connect("draw", godot::Callable(this, "_on_histogram_draw"));
    add_child(histogram_draw_ctrl_);

    telemetry_lbl_ = memnew(godot::Label);
    telemetry_lbl_->set_text("No image loaded.");
    telemetry_lbl_->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
    add_child(telemetry_lbl_);

    _sync_toolbar_state();
}

void ImagePreviewCanvasControl::_sync_toolbar_state() {
    if (!ui_built_) return;
    updating_ui_ = true;
    if (channel_opt_) {
        channel_opt_->select(static_cast<int32_t>(view_mode_));
    }
    if (tile_2x2_chk_) {
        tile_2x2_chk_->set_pressed_no_signal(tile_preview_enabled_);
    }
    if (compare_source_chk_) {
        compare_source_chk_->set_pressed_no_signal(compare_source_);
    }
    if (zoom_opt_) {
        zoom_opt_->select(zoom_mode_);
    }
    updating_ui_ = false;
}

godot::PackedStringArray ImagePreviewCanvasControl::get_domain_semantic_tags() const {
    godot::PackedStringArray tags;
    tags.append("images");
    tags.append("preview");
    tags.append("histogram");
    tags.append("tile_seam");
    return tags;
}

void ImagePreviewCanvasControl::bind_domain_asset(
    const godot::Ref<godot::Resource> &p_asset,
    const godot::Ref<ToolContext> &p_context
) {
    _disconnect_asset();
    bound_asset_.unref();
    tool_context_ = p_context;

    if (p_asset.is_null()) {
        set_preview_images({}, {});
        return;
    }

    if (auto *proc_asset = godot::Object::cast_to<ImageProcessingAssetResource>(p_asset.ptr())) {
        bound_asset_ = godot::Ref<ImageProcessingAssetResource>(proc_asset);
        bound_asset_->connect("pipeline_changed", godot::Callable(this, "_on_asset_pipeline_changed"));
        set_preview_images(bound_asset_->evaluate_pipeline(), bound_asset_->resolve_source_image());
        return;
    }

    if (auto *tex = godot::Object::cast_to<godot::Texture2D>(p_asset.ptr())) {
        godot::Ref<godot::Image> img = tex->get_image();
        set_preview_images(img, img);
        return;
    }

    if (auto *img = godot::Object::cast_to<godot::Image>(p_asset.ptr())) {
        godot::Ref<godot::Image> ref_img(img);
        set_preview_images(ref_img, ref_img);
    }
}

void ImagePreviewCanvasControl::set_preview_images(
    const godot::Ref<godot::Image> &p_processed,
    const godot::Ref<godot::Image> &p_source
) {
    processed_image_ = p_processed;
    source_image_    = p_source;
    refresh_preview();
}

void ImagePreviewCanvasControl::set_channel_view_mode(ChannelViewMode p_mode) {
    if (view_mode_ == p_mode) return;
    view_mode_ = p_mode;
    _sync_toolbar_state();
    refresh_preview();
}

void ImagePreviewCanvasControl::set_tile_preview_enabled(bool p_enabled) {
    if (tile_preview_enabled_ == p_enabled) return;
    tile_preview_enabled_ = p_enabled;
    _sync_toolbar_state();
    refresh_preview();
}

void ImagePreviewCanvasControl::set_compare_source_enabled(bool p_enabled) {
    if (compare_source_ == p_enabled) return;
    compare_source_ = p_enabled;
    _sync_toolbar_state();
    refresh_preview();
}

void ImagePreviewCanvasControl::refresh_preview() {
    _rebuild_display_texture();
    emit_signal("preview_updated");
}

void ImagePreviewCanvasControl::_rebuild_display_texture() {
    if (!ui_built_) {
        return;
    }

    godot::Ref<godot::Image> active = (compare_source_ && source_image_.is_valid() && !source_image_->is_empty())
        ? source_image_
        : processed_image_;
    if ((active.is_null() || active->is_empty()) && source_image_.is_valid()) {
        active = source_image_;
    }

    if (active.is_null() || active->is_empty()) {
        display_texture_.unref();
        cached_bins_.clear();
        cached_peak_bin_count_ = 0;
        if (preview_rect_) {
            preview_rect_->set_texture(godot::Ref<godot::Texture2D>());
        }
        if (telemetry_lbl_) {
            telemetry_lbl_->set_text("No image loaded.");
        }
        if (histogram_draw_ctrl_) {
            histogram_draw_ctrl_->queue_redraw();
        }
        return;
    }

    // Update histogram diagnostics from active image.
    const godot::Dictionary stats = ImageBufferBridge::compute_histogram_stats(active);
    cached_bins_                  = stats.get("bins", godot::PackedInt32Array());
    cached_peak_bin_count_        = static_cast<int32_t>(stats.get("peak_bin_count", 0));

    godot::Ref<godot::Image> display_img;
    if (view_mode_ == VIEW_RGBA) {
        std::vector<core::PixelRGBA32FPOD> rgba;
        int32_t w = 0, h = 0;
        if (ImageBufferBridge::image_to_rgba32f(active, rgba, w, h)) {
            display_img = ImageBufferBridge::rgba32f_to_image(rgba.data(), w, h);
        }
    } else if (view_mode_ == VIEW_SOBEL_EDGE) {
        godot::Ref<godot::Image> edge = ImageBufferBridge::compute_sobel_gradient_map(active);
        std::vector<float> vals;
        int32_t w = 0, h = 0;
        if (ImageBufferBridge::image_to_r32f(edge, 0, vals, w, h)) {
            std::vector<core::PixelRGBA32FPOD> rgba(vals.size());
            for (size_t i = 0; i < vals.size(); ++i) {
                const float v = std::clamp(vals[i] * 2.5f, 0.0f, 1.0f);
                rgba[i]       = core::PixelRGBA32FPOD{v, v, v, 1.0f};
            }
            display_img = ImageBufferBridge::rgba32f_to_image(rgba.data(), w, h);
        }
    } else if (view_mode_ == VIEW_LUMA) {
        std::vector<core::PixelRGBA32FPOD> rgba;
        int32_t w = 0, h = 0;
        if (ImageBufferBridge::image_to_rgba32f(active, rgba, w, h)) {
            for (auto &px : rgba) {
                const float l = core::rec709_luma(px);
                px            = core::PixelRGBA32FPOD{l, l, l, 1.0f};
            }
            display_img = ImageBufferBridge::rgba32f_to_image(rgba.data(), w, h);
        }
    } else {
        const int32_t ch = static_cast<int32_t>(view_mode_) - 1;
        std::vector<float> vals;
        int32_t w = 0, h = 0;
        if (ImageBufferBridge::image_to_r32f(active, ch, vals, w, h)) {
            std::vector<core::PixelRGBA32FPOD> rgba(vals.size());
            for (size_t i = 0; i < vals.size(); ++i) {
                const float v = std::clamp(vals[i], 0.0f, 1.0f);
                rgba[i]       = core::PixelRGBA32FPOD{v, v, v, 1.0f};
            }
            display_img = ImageBufferBridge::rgba32f_to_image(rgba.data(), w, h);
        }
    }

    if (display_img.is_null() || display_img->is_empty()) {
        display_img = active;
    }

    if (tile_preview_enabled_) {
        const int32_t w = display_img->get_width();
        const int32_t h = display_img->get_height();
        if (w > 0 && h > 0) {
            godot::Ref<godot::Image> tiled = godot::Image::create_empty(w * 2, h * 2, false, display_img->get_format());
            if (tiled.is_valid()) {
                const godot::Rect2i src_r(0, 0, w, h);
                tiled->blit_rect(display_img, src_r, godot::Vector2i(0, 0));
                tiled->blit_rect(display_img, src_r, godot::Vector2i(w, 0));
                tiled->blit_rect(display_img, src_r, godot::Vector2i(0, h));
                tiled->blit_rect(display_img, src_r, godot::Vector2i(w, h));
                display_img = tiled;
            }
        }
    }

    if (display_texture_.is_null() ||
        display_texture_->get_width() != display_img->get_width() ||
        display_texture_->get_height() != display_img->get_height() ||
        display_texture_->get_format() != display_img->get_format()) {
        display_texture_ = godot::ImageTexture::create_from_image(display_img);
    } else {
        display_texture_->update(display_img);
    }

    if (preview_rect_) {
        preview_rect_->set_texture(display_texture_);
        if (zoom_mode_ == 0) {
            preview_rect_->set_expand_mode(godot::TextureRect::EXPAND_IGNORE_SIZE);
            preview_rect_->set_custom_minimum_size(godot::Vector2(0.0f, 0.0f));
        } else {
            const float scale = (zoom_mode_ == 2) ? 2.0f : 1.0f;
            preview_rect_->set_expand_mode(godot::TextureRect::EXPAND_IGNORE_SIZE);
            preview_rect_->set_custom_minimum_size(godot::Vector2(
                static_cast<float>(display_img->get_width()) * scale,
                static_cast<float>(display_img->get_height()) * scale
            ));
        }
    }

    if (telemetry_lbl_) {
        const float min_l  = static_cast<float>(stats.get("min_luma", 0.0));
        const float mean_l = static_cast<float>(stats.get("mean_luma", 0.0));
        const float max_l  = static_cast<float>(stats.get("max_luma", 0.0));
        const float std_l  = static_cast<float>(stats.get("std_dev_luma", 0.0));
        const float p05    = static_cast<float>(stats.get("p05_luma", 0.0));
        const float p50    = static_cast<float>(stats.get("p50_luma", 0.0));
        const float p95    = static_cast<float>(stats.get("p95_luma", 0.0));

        telemetry_lbl_->set_text(godot::vformat(
            "%dx%d (%s) | Luma min=%.3f mean=%.3f max=%.3f std=%.3f | p05=%.2f p50=%.2f p95=%.2f",
            active->get_width(),
            active->get_height(),
            compare_source_ ? "Source" : "Processed",
            min_l, mean_l, max_l, std_l, p05, p50, p95
        ));
    }

    if (histogram_draw_ctrl_) {
        histogram_draw_ctrl_->queue_redraw();
    }
}

void ImagePreviewCanvasControl::_on_asset_pipeline_changed() {
    if (bound_asset_.is_valid()) {
        set_preview_images(bound_asset_->evaluate_pipeline(), bound_asset_->resolve_source_image());
    }
}

void ImagePreviewCanvasControl::_on_channel_selected(int64_t p_index) {
    if (updating_ui_ || !channel_opt_) return;
    set_channel_view_mode(static_cast<ChannelViewMode>(channel_opt_->get_item_id(static_cast<int32_t>(p_index))));
}

void ImagePreviewCanvasControl::_on_tile_2x2_toggled(bool p_pressed) {
    if (updating_ui_) return;
    set_tile_preview_enabled(p_pressed);
}

void ImagePreviewCanvasControl::_on_compare_source_toggled(bool p_pressed) {
    if (updating_ui_) return;
    set_compare_source_enabled(p_pressed);
}

void ImagePreviewCanvasControl::_on_zoom_selected(int64_t p_index) {
    if (updating_ui_) return;
    zoom_mode_ = static_cast<int32_t>(p_index);
    _rebuild_display_texture();
}

void ImagePreviewCanvasControl::_on_histogram_draw() {
    if (!histogram_draw_ctrl_) return;

    const godot::Vector2 sz = histogram_draw_ctrl_->get_size();
    histogram_draw_ctrl_->draw_rect(godot::Rect2(godot::Vector2(0.0f, 0.0f), sz), godot::Color(0.08f, 0.09f, 0.11f, 1.0f), true);
    histogram_draw_ctrl_->draw_rect(godot::Rect2(godot::Vector2(0.0f, 0.0f), sz), godot::Color(0.24f, 0.28f, 0.34f, 1.0f), false, 1.0f);

    if (cached_bins_.is_empty() || cached_peak_bin_count_ <= 0 || sz.x <= 2.0f || sz.y <= 4.0f) {
        return;
    }

    const int64_t n_bins = cached_bins_.size();
    const float bar_w    = sz.x / static_cast<float>(n_bins);
    const float max_h    = sz.y - 4.0f;
    const float inv_peak = 1.0f / static_cast<float>(cached_peak_bin_count_);

    for (int64_t i = 0; i < n_bins; ++i) {
        const int32_t cnt = cached_bins_[i];
        if (cnt <= 0) continue;
        const float norm_h = std::min(1.0f, static_cast<float>(cnt) * inv_peak) * max_h;
        const float x      = static_cast<float>(i) * bar_w;
        const float t      = static_cast<float>(i) / 255.0f;
        const godot::Color col(0.25f + 0.65f * t, 0.55f + 0.35f * t, 0.85f, 0.90f);
        histogram_draw_ctrl_->draw_rect(
            godot::Rect2(x, sz.y - norm_h - 2.0f, std::max(1.0f, bar_w), norm_h),
            col,
            true
        );
    }
}

} // namespace ideam::godot_ext
