#pragma once

/**
 * @file vector_graphic_editor_control.h
 * @brief Mini-Illustrator / Inkscape / Aseprite 2D Vector & Icon Studio (`DomainToolInterface`)
 *        wrapping `VectorIconEditorControl` with tool strip, palette swatch picker, ops/layers
 *        list, surface-mark tools, and geometric `.svg` subset import/export.
 */

#include "export.h"
#include "godot/controls/ideam_asset_picker.h"
#include "godot/controls/ideam_resource_link_control.h"
#include "godot/geometry/resources/vector_graphic_resource.h"
#include "godot/geometry/ui/vector_icon_editor_control.h"
#include "godot/primitives/palette_budget_resource.h"
#include "godot/tools/domain/domain_tool_interface.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <array>
#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Tier 1 `DomainToolInterface` 2D vector studio wrapping `VectorIconEditorControl`.
 */
class IDEAM_SPATIAL_API VectorGraphicEditorControl : public godot::VBoxContainer, public DomainToolInterface {
    GDCLASS(VectorGraphicEditorControl, godot::VBoxContainer)

private:
    godot::Ref<VectorGraphicResource> graphic_;
    godot::Ref<PaletteBudgetResource> palette_budget_;
    godot::Ref<ToolContext> tool_context_;
    bool ui_built_ = false;
    bool stroke_target_mode_ = false;

    VectorIconEditorControl *canvas_ = nullptr;
    godot::OptionButton *grid_opt_   = nullptr;
    godot::Button *snap_btn_         = nullptr;
    godot::SpinBox *stroke_w_spin_               = nullptr;
    IdeamResourceLinkControl *spline_link_ctrl_ = nullptr;
    godot::OptionButton *png_res_opt_           = nullptr;
    godot::Label *status_label_                 = nullptr;
    uint64_t asset_picker_id_                   = 0u;

    std::array<godot::Button *, 7> tool_btns_{};
    godot::Button *fill_target_btn_   = nullptr;
    godot::Button *stroke_target_btn_ = nullptr;
    std::array<godot::Button *, 8> swatch_btns_{};
    godot::Label *ops_header_label_   = nullptr;
    godot::VBoxContainer *ops_box_    = nullptr;

    void _ensure_ui();
    void _connect_graphic_signals();
    void _disconnect_graphic_signals();
    void _sync_tool_buttons();
    void _sync_swatch_buttons();
    void _rebuild_ops_list();

    void _on_graphic_changed();
    void _on_tool_pressed(int p_tool_id);
    void _on_grid_selected(int p_idx);
    void _on_snap_toggled(bool p_enabled);
    void _on_stroke_width_changed(double p_val);
    void _on_target_mode_pressed(bool p_stroke);
    void _on_swatch_pressed(int p_slot);
    void _on_no_stroke_pressed();
    void _on_eyedropper_picked(int p_slot);
    void _on_add_mark_pressed();
    void _on_clear_marks_pressed();
    void _on_clear_all_pressed();
    void _on_import_svg_pressed();
    void _on_export_svg_pressed();
    void _on_import_spline_2d_pressed();
    void _on_spline_link_changed(const godot::Ref<IdeamResourceLink> &p_link);
    void _on_export_png_pressed();
    void _on_picker_asset_selected(const godot::Dictionary &p_result);
    IdeamAssetPicker *_get_or_create_picker();
    void _cleanup_picker();

protected:
    static void _bind_methods();

public:
    VectorGraphicEditorControl();
    ~VectorGraphicEditorControl() override;

    void _ready() override;
    void _exit_tree() override;

    void bind_domain_asset(
        const godot::Ref<godot::Resource> &p_asset,
        const godot::Ref<ToolContext> &p_context
    ) override;
    [[nodiscard]] godot::StringName get_domain_tool_id() const override { return godot::StringName("VectorGraphicEditor"); }
    [[nodiscard]] godot::PackedStringArray get_domain_semantic_tags() const override;

    void set_graphic(const godot::Ref<VectorGraphicResource> &p_graphic);
    [[nodiscard]] godot::Ref<VectorGraphicResource> get_graphic() const { return graphic_; }

    void set_palette_budget(const godot::Ref<PaletteBudgetResource> &p_palette);
    [[nodiscard]] godot::Ref<PaletteBudgetResource> get_palette_budget() const { return palette_budget_; }

    [[nodiscard]] VectorIconEditorControl *get_canvas() const { return canvas_; }
    void refresh_view();
};

} // namespace ideam::godot_ext
