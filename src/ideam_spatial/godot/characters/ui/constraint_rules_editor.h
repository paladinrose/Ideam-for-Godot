#pragma once

/**
 * @file constraint_rules_editor.h
 * @brief Parameters, Couplings, Landmarks & Bridge Rules Authoring Panel
 *        (`ConstraintRulesEditor`, `godot::VBoxContainer`) in `src/ideam_spatial/godot/characters/ui/`.
 *
 * Exposes complete CRUD UI for all schema constraint tables on `BodyPlanResource`:
 *   - Parameter Bounds (`min`, `default`, `max`, category, target, symmetry)
 *   - Coupling Rules (`source_param -> target_param`, weight)
 *   - Topology Landmarks (`scaffold_node_id`, `u`, `v`, normal offset, sharpness)
 *   - Topological Bridge Rules (`node_a <-> node_b`, driving param, crease/fold thresholds)
 */

#include "export.h"
#include "godot/characters/body_plan_resource.h"

#include <godot_cpp/classes/item_list.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/tab_bar.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

namespace ideam::godot_ext {

/**
 * @brief Tier 1 domain tool panel for editing `BodyPlanResource` constraint tables.
 */
class IDEAM_SPATIAL_API ConstraintRulesEditor : public godot::VBoxContainer {
    GDCLASS(ConstraintRulesEditor, godot::VBoxContainer)

private:
    godot::Ref<BodyPlanResource> body_plan_;
    int active_tab_ = 0; // 0=ParamBounds, 1=Couplings, 2=Landmarks, 3=BridgeRules
    bool ui_built_  = false;

    godot::TabBar *section_tabs_   = nullptr;
    godot::ItemList *entries_list_ = nullptr;

    godot::LineEdit *field_a_edit_ = nullptr;
    godot::LineEdit *field_b_edit_ = nullptr;
    godot::SpinBox *val_a_spin_    = nullptr;
    godot::SpinBox *val_b_spin_    = nullptr;
    godot::SpinBox *val_c_spin_    = nullptr;

    void _build_ui();
    void _update_field_placeholders();

    void _on_tab_changed(int p_tab);
    void _on_add_entry_pressed();
    void _on_remove_entry_pressed();
    void _on_plan_changed();

protected:
    static void _bind_methods();

public:
    ConstraintRulesEditor();
    ~ConstraintRulesEditor() override = default;

    void _ready() override;

    void set_body_plan(const godot::Ref<BodyPlanResource> &p_plan);
    [[nodiscard]] godot::Ref<BodyPlanResource> get_body_plan() const { return body_plan_; }

    void refresh_ui();
};

} // namespace ideam::godot_ext
