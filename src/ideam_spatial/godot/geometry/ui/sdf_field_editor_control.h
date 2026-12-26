#pragma once

/**
 * @file sdf_field_editor_control.h
 * @brief Photoshop / MagicaCSG-style non-destructive CSG Outliner & Layer Panel
 *        (`DomainToolInterface`) for authoring `SDFFieldResource` layers and runtime deltas.
 */

#include "export.h"
#include "godot/controls/ideam_resource_link_control.h"
#include "godot/geometry/resources/sdf_field_resource.h"
#include "godot/tools/domain/domain_tool_interface.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/menu_button.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Tier 1 `DomainToolInterface` editor control for `SDFFieldResource` CSG layer stacks.
 */
class IDEAM_SPATIAL_API SDFFieldEditorControl : public godot::VBoxContainer, public DomainToolInterface {
    GDCLASS(SDFFieldEditorControl, godot::VBoxContainer)

private:
    godot::Ref<SDFFieldResource> sdf_field_;
    godot::Ref<ToolContext> tool_context_;
    uint64_t bound_volume_id_ = 0u;
    int selected_layer_index_ = -1;
    bool syncing_ui_          = false;
    bool ui_built_            = false;
    bool rebuild_queued_      = false;
    bool deltas_expanded_     = true;

    // Header bar
    godot::Label *stats_label_       = nullptr;
    godot::MenuButton *add_more_btn_ = nullptr;

    // Layer stack list
    godot::ScrollContainer *layer_scroll_ = nullptr;
    godot::VBoxContainer *layer_list_box_ = nullptr;

    // Contextual mini-inspector
    godot::PanelContainer *inspector_panel_ = nullptr;
    godot::LineEdit *name_edit_             = nullptr;
    godot::OptionButton *combine_opt_       = nullptr;
    godot::SpinBox *smooth_k_spin_          = nullptr;
    godot::OptionButton *style_slot_opt_    = nullptr;

    godot::SpinBox *pos_x_ = nullptr;
    godot::SpinBox *pos_y_ = nullptr;
    godot::SpinBox *pos_z_ = nullptr;
    godot::SpinBox *rot_x_ = nullptr;
    godot::SpinBox *rot_y_ = nullptr;
    godot::SpinBox *rot_z_ = nullptr;

    godot::HBoxContainer *radius_row_     = nullptr;
    godot::Label *radius_label_           = nullptr;
    godot::SpinBox *radius_spin_          = nullptr;
    godot::HBoxContainer *sec_radius_row_ = nullptr;
    godot::Label *sec_radius_label_       = nullptr;
    godot::SpinBox *sec_radius_spin_      = nullptr;

    godot::HBoxContainer *size_row_ = nullptr;
    godot::Label *size_label_       = nullptr;
    godot::SpinBox *size_x_         = nullptr;
    godot::SpinBox *size_y_         = nullptr;
    godot::SpinBox *size_z_         = nullptr;

    godot::HBoxContainer *cap_a_row_ = nullptr;
    godot::SpinBox *cap_ax_          = nullptr;
    godot::SpinBox *cap_ay_          = nullptr;
    godot::SpinBox *cap_az_          = nullptr;
    godot::HBoxContainer *cap_b_row_ = nullptr;
    godot::SpinBox *cap_bx_          = nullptr;
    godot::SpinBox *cap_by_          = nullptr;
    godot::SpinBox *cap_bz_          = nullptr;

    godot::HBoxContainer *mirror_row_ = nullptr;
    godot::CheckBox *mirror_x_cb_     = nullptr;
    godot::CheckBox *mirror_y_cb_     = nullptr;
    godot::CheckBox *mirror_z_cb_     = nullptr;

    godot::HBoxContainer *source_row_         = nullptr;
    IdeamResourceLinkControl *source_link_ctrl_ = nullptr;

    godot::HBoxContainer *lathe_preset_row_ = nullptr;
    godot::HBoxContainer *lathe_opts_row_   = nullptr;
    godot::CheckBox *lathe_closed_cb_       = nullptr;
    godot::OptionButton *lathe_axis_opt_    = nullptr;
    godot::SpinBox *lathe_subdiv_spin_      = nullptr;
    godot::HBoxContainer *lathe_flute_row_  = nullptr;
    godot::SpinBox *lathe_flute_count_spin_ = nullptr;
    godot::SpinBox *lathe_flute_depth_spin_ = nullptr;

    // Live Runtime Deltas drawer
    godot::Button *deltas_toggle_btn_ = nullptr;
    godot::HBoxContainer *deltas_body_ = nullptr;
    godot::Label *deltas_info_label_  = nullptr;

    void _ensure_ui();
    void _connect_field_signals();
    void _disconnect_field_signals();
    void _queue_rebuild();
    void _rebuild_layer_list();
    void _sync_mini_inspector();
    void _sync_stats_and_deltas();
    void _apply_mini_inspector_to_layer();

    static godot::String _combine_badge(int p_combine);
    static godot::Color _style_slot_color(int p_slot);
    static godot::String _kind_short_label(int p_kind);
    static godot::SpinBox *_make_spin(double p_min, double p_max, double p_step, double p_val);

    void _on_field_changed();
    void _on_volume_layer_changed(int p_layer_index);
    void _on_quick_add(int p_kind);
    void _on_add_more_id_pressed(int p_id);
    void _on_row_visibility_toggled(bool p_pressed, int p_index);
    void _on_row_combine_cycled(int p_index);
    void _on_row_selected(int p_index);
    void _on_row_move(int p_index, int p_delta);
    void _on_row_duplicate(int p_index);
    void _on_row_delete(int p_index);
    void _on_inspector_value_changed(double p_val);
    void _on_inspector_int_selected(int p_idx);
    void _on_inspector_text_submitted(const godot::String &p_text);
    void _on_inspector_bool_toggled(bool p_pressed);
    void _on_source_link_changed(const godot::Ref<IdeamResourceLink> &p_link);
    void _on_lathe_preset_pressed(const godot::String &p_preset_name);
    void _on_edit_source_spline_pressed();
    void _on_deltas_toggle();
    void _on_bake_deltas();
    void _on_clear_deltas();

protected:
    static void _bind_methods();

public:
    SDFFieldEditorControl();
    ~SDFFieldEditorControl() override;

    void _ready() override;
    void _exit_tree() override;

    // --- DomainToolInterface ---
    void bind_domain_asset(
        const godot::Ref<godot::Resource> &p_asset,
        const godot::Ref<ToolContext> &p_context
    ) override;
    [[nodiscard]] godot::StringName get_domain_tool_id() const override { return godot::StringName("SDFFieldEditor"); }
    [[nodiscard]] godot::PackedStringArray get_domain_semantic_tags() const override;

    void set_sdf_field(const godot::Ref<SDFFieldResource> &p_field);
    [[nodiscard]] godot::Ref<SDFFieldResource> get_sdf_field() const { return sdf_field_; }

    void bind_volume_node(godot::Object *p_volume_node);
    void set_selected_layer_index(int p_index);
    [[nodiscard]] int get_selected_layer_index() const noexcept { return selected_layer_index_; }
    void refresh_view();
};

} // namespace ideam::godot_ext
