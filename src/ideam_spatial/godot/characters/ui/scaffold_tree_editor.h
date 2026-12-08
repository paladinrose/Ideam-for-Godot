#pragma once

/**
 * @file scaffold_tree_editor.h
 * @brief Volumes & Hierarchy Authoring Panel (`ScaffoldTreeEditor`, `godot::VBoxContainer`)
 *        in `src/ideam_spatial/godot/characters/ui/`.
 *
 * Lets authors build a Loomis `FormScaffoldResource` from scratch:
 *   - Inspect and navigate the parent/child volume hierarchy in a Godot `Tree`.
 *   - Add new volumes (any of the 8 `ScaffoldPrimitiveType`s, including `PRIMITIVE_SPLINE_CAGE`),
 *     promote analytic volumes to editable spline cages, mirror across X (`_L <-> _R`),
 *     reparent, or remove volumes.
 *   - Edit local offset, half-extents, mass weight, and ground-support flags live.
 */

#include "export.h"
#include "godot/characters/body_plan_resource.h"
#include "godot/design/form_scaffold_resource.h"

#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/tree.hpp>
#include <godot_cpp/classes/tree_item.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

namespace ideam::godot_ext {

/**
 * @brief Tier 1 domain tool panel for editing scaffold volume hierarchies inside a `BodyPlanResource`.
 */
class IDEAM_SPATIAL_API ScaffoldTreeEditor : public godot::VBoxContainer {
    GDCLASS(ScaffoldTreeEditor, godot::VBoxContainer)

private:
    godot::Ref<BodyPlanResource> body_plan_;
    int selected_node_id_ = -1;
    bool updating_ui_     = false;
    bool ui_built_        = false;

    godot::Tree *tree_                 = nullptr;
    godot::LineEdit *name_edit_        = nullptr;
    godot::OptionButton *prim_opt_     = nullptr;
    godot::SpinBox *off_x_             = nullptr;
    godot::SpinBox *off_y_             = nullptr;
    godot::SpinBox *off_z_             = nullptr;
    godot::SpinBox *ext_x_             = nullptr;
    godot::SpinBox *ext_y_             = nullptr;
    godot::SpinBox *ext_z_             = nullptr;
    godot::SpinBox *mass_spin_         = nullptr;
    godot::CheckBox *support_chk_      = nullptr;

    void _build_ui();
    void _sync_inspector_from_selection();
    [[nodiscard]] godot::Ref<FormScaffoldResource> _resolve_scaffold() const;
    [[nodiscard]] static godot::String _primitive_label(int p_type);

    void _on_tree_selected();
    void _on_add_volume_pressed();
    void _on_add_cage_pressed();
    void _on_convert_to_cage_pressed();
    void _on_mirror_x_pressed();
    void _on_remove_volume_pressed();
    void _on_clear_blank_pressed();
    void _on_property_edited();
    void _on_primitive_selected(int p_idx);
    void _on_spin_changed(double p_val);
    void _on_support_toggled(bool p_pressed);
    void _on_plan_changed();

protected:
    static void _bind_methods();

public:
    ScaffoldTreeEditor();
    ~ScaffoldTreeEditor() override = default;

    void _ready() override;

    void set_body_plan(const godot::Ref<BodyPlanResource> &p_plan);
    [[nodiscard]] godot::Ref<BodyPlanResource> get_body_plan() const { return body_plan_; }
    [[nodiscard]] int get_selected_node_id() const noexcept { return selected_node_id_; }

    void refresh_ui();
};

} // namespace ideam::godot_ext
