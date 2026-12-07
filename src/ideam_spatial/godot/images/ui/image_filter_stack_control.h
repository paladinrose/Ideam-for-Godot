#pragma once

/**
 * @file image_filter_stack_control.h
 * @brief Tier 1 `DomainTool` editor (`ImageFilterStackControl`) for `ImageProcessingAssetResource`.
 *
 * Hosts an ordered filter-stack `ItemList` (add, toggle, move up/down, remove, reset),
 * dynamic parameter widgets for the selected `ImagePipelineStepResource`, Materializer PBR
 * slot/directory/format export controls, and an embedded `ImagePreviewCanvasControl`.
 *
 * Child widgets are built lazily inside `_ready()` (`_build_ui()`).
 *
 * @note Thread-safety: UI control inheriting `godot::VBoxContainer`; all calls must run on the main thread.
 */

#include "export.h"
#include "godot/images/image_pipeline_step_resource.h"
#include "godot/images/image_processing_asset_resource.h"
#include "godot/images/ui/image_preview_canvas_control.h"
#include "godot/tools/domain/domain_tool_interface.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/item_list.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Interactive filter-stack editor and Materializer PBR exporter for `ImageProcessingAssetResource`.
 */
class IDEAM_SPATIAL_API ImageFilterStackControl : public godot::VBoxContainer, public DomainToolInterface {
    GDCLASS(ImageFilterStackControl, godot::VBoxContainer)

private:
    godot::Ref<ImageProcessingAssetResource> asset_;
    godot::Ref<ToolContext> tool_context_;

    int32_t selected_step_index_ = -1;
    bool ui_built_               = false;
    bool updating_ui_            = false;

    godot::OptionButton *add_op_opt_          = nullptr;
    godot::Button *add_step_btn_              = nullptr;
    godot::ItemList *steps_list_              = nullptr;
    godot::VBoxContainer *params_box_         = nullptr;
    godot::LineEdit *material_set_edit_       = nullptr;
    godot::OptionButton *slot_opt_            = nullptr;
    godot::LineEdit *export_dir_edit_         = nullptr;
    godot::OptionButton *export_fmt_opt_      = nullptr;
    godot::CheckBox *auto_normal_chk_         = nullptr;
    godot::Label *status_lbl_                 = nullptr;
    ImagePreviewCanvasControl *preview_ctrl_  = nullptr;

    void _build_ui();
    void _disconnect_asset();
    void _sync_all_from_asset();
    void _rebuild_steps_list();
    void _rebuild_step_parameters();
    void _sync_export_controls();
    void _commit_step_param(const godot::String &p_key, const godot::Variant &p_value, const godot::String &p_action_label);

protected:
    static void _bind_methods();

public:
    ImageFilterStackControl() = default;
    ~ImageFilterStackControl() override;

    void _ready() override;

    // --- DomainToolInterface ---
    void bind_domain_asset(
        const godot::Ref<godot::Resource> &p_asset,
        const godot::Ref<ToolContext> &p_context
    ) override;

    [[nodiscard]] godot::StringName get_domain_tool_id() const override {
        return godot::StringName("ImageFilterStackControl");
    }

    [[nodiscard]] godot::StringName get_domain_help_topic_id() const override {
        return godot::StringName("IdeamImages");
    }

    [[nodiscard]] godot::PackedStringArray get_domain_semantic_tags() const override;

    void set_processing_asset(const godot::Ref<ImageProcessingAssetResource> &p_asset);
    [[nodiscard]] godot::Ref<ImageProcessingAssetResource> get_processing_asset() const { return asset_; }

    void evaluate_and_refresh();
    godot::Dictionary export_for_materializer();

    // --- UI Signal Callbacks ---
    void _on_asset_pipeline_changed();
    void _on_add_step_pressed();
    void _on_step_selected(int64_t p_index);
    void _on_toggle_step_pressed();
    void _on_move_up_pressed();
    void _on_move_down_pressed();
    void _on_remove_step_pressed();
    void _on_reset_step_pressed();
    void _on_param_float_changed(double p_val, const godot::String &p_key);
    void _on_param_int_changed(double p_val, const godot::String &p_key);
    void _on_param_enum_changed(int64_t p_index, const godot::String &p_key);
    void _on_param_bool_toggled(bool p_pressed, const godot::String &p_key);
    void _on_material_set_changed(const godot::String &p_text);
    void _on_slot_selected(int64_t p_index);
    void _on_export_dir_changed(const godot::String &p_text);
    void _on_export_fmt_selected(int64_t p_index);
    void _on_auto_normal_toggled(bool p_pressed);
    void _on_evaluate_pressed();
    void _on_export_pressed();
};

} // namespace ideam::godot_ext
