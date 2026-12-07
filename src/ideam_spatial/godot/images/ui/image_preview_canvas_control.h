#pragma once

/**
 * @file image_preview_canvas_control.h
 * @brief Tier 1 `DomainTool` preview & diagnostics control (`ImagePreviewCanvasControl`)
 *        for `ideam_spatial/godot/images/ui/`.
 *
 * Provides RGBA/channel/luminance/Sobel-edge visualization, 2x2 toroidal tile-seam
 * previewing, source-vs-processed comparison toggle, and a live 256-bin Rec.709 luminance
 * histogram + percentile telemetry strip (`min`, `mean`, `std`, `p05`, `p50`, `p95`).
 *
 * Child widgets are built lazily inside `_ready()` (`_build_ui()`).
 *
 * @note Thread-safety: UI control inheriting `godot::VBoxContainer`; all calls must occur on the main thread.
 */

#include "export.h"
#include "godot/images/image_processing_asset_resource.h"
#include "godot/tools/domain/domain_tool_interface.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/texture_rect.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Interactive image preview, channel isolator, 2x2 tile-seam checker, and histogram widget.
 */
class IDEAM_SPATIAL_API ImagePreviewCanvasControl : public godot::VBoxContainer, public DomainToolInterface {
    GDCLASS(ImagePreviewCanvasControl, godot::VBoxContainer)

public:
    /**
     * @brief Channel/diagnostic display mode for the preview viewport.
     */
    enum ChannelViewMode : int32_t {
        VIEW_RGBA       = 0,
        VIEW_RED        = 1,
        VIEW_GREEN      = 2,
        VIEW_BLUE       = 3,
        VIEW_ALPHA      = 4,
        VIEW_LUMA       = 5,
        VIEW_SOBEL_EDGE = 6
    };

private:
    godot::Ref<ImageProcessingAssetResource> bound_asset_;
    godot::Ref<ToolContext> tool_context_;
    godot::Ref<godot::Image> processed_image_;
    godot::Ref<godot::Image> source_image_;
    godot::Ref<godot::ImageTexture> display_texture_;

    ChannelViewMode view_mode_  = VIEW_RGBA;
    bool tile_preview_enabled_  = false;
    bool compare_source_        = false;
    int32_t zoom_mode_          = 0; // 0 = Fit, 1 = 100%, 2 = 200%
    bool ui_built_              = false;
    bool updating_ui_           = false;

    godot::PackedInt32Array cached_bins_;
    int32_t cached_peak_bin_count_ = 0;

    godot::OptionButton *channel_opt_       = nullptr;
    godot::CheckBox *tile_2x2_chk_          = nullptr;
    godot::CheckBox *compare_source_chk_    = nullptr;
    godot::OptionButton *zoom_opt_          = nullptr;
    godot::ScrollContainer *preview_scroll_ = nullptr;
    godot::TextureRect *preview_rect_       = nullptr;
    godot::Control *histogram_draw_ctrl_    = nullptr;
    godot::Label *telemetry_lbl_            = nullptr;

    void _build_ui();
    void _disconnect_asset();
    void _rebuild_display_texture();
    void _sync_toolbar_state();

protected:
    static void _bind_methods();

public:
    ImagePreviewCanvasControl() = default;
    ~ImagePreviewCanvasControl() override;

    void _ready() override;

    // --- DomainToolInterface ---
    void bind_domain_asset(
        const godot::Ref<godot::Resource> &p_asset,
        const godot::Ref<ToolContext> &p_context
    ) override;

    [[nodiscard]] godot::StringName get_domain_tool_id() const override {
        return godot::StringName("ImagePreviewCanvasControl");
    }

    [[nodiscard]] godot::StringName get_domain_help_topic_id() const override {
        return godot::StringName("IdeamImages");
    }

    [[nodiscard]] godot::PackedStringArray get_domain_semantic_tags() const override;

    // --- Preview API ---
    void set_preview_images(
        const godot::Ref<godot::Image> &p_processed,
        const godot::Ref<godot::Image> &p_source = godot::Ref<godot::Image>()
    );
    [[nodiscard]] godot::Ref<godot::Image> get_processed_image() const { return processed_image_; }
    [[nodiscard]] godot::Ref<godot::Image> get_source_image() const { return source_image_; }

    void set_channel_view_mode(ChannelViewMode p_mode);
    [[nodiscard]] ChannelViewMode get_channel_view_mode() const noexcept { return view_mode_; }

    void set_tile_preview_enabled(bool p_enabled);
    [[nodiscard]] bool is_tile_preview_enabled() const noexcept { return tile_preview_enabled_; }

    void set_compare_source_enabled(bool p_enabled);
    [[nodiscard]] bool is_compare_source_enabled() const noexcept { return compare_source_; }

    void refresh_preview();

    // --- UI Signal Callbacks ---
    void _on_asset_pipeline_changed();
    void _on_channel_selected(int64_t p_index);
    void _on_tile_2x2_toggled(bool p_pressed);
    void _on_compare_source_toggled(bool p_pressed);
    void _on_zoom_selected(int64_t p_index);
    void _on_histogram_draw();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ImagePreviewCanvasControl::ChannelViewMode);
