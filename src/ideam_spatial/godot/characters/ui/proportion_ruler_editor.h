#pragma once

/**
 * @file proportion_ruler_editor.h
 * @brief Proportion Rulers DAG Authoring Panel (`ProportionRulerEditor`, `godot::VBoxContainer`)
 *        in `src/ideam_spatial/godot/characters/ui/`.
 *
 * Lets authors construct and edit `ProportionRulerGraphResource` DAGs from scratch:
 *   - Choose canonical unit type (`HEAD_HEIGHT`, `SHOULDER_HEIGHT`, `KEEL_LENGTH`, `CUSTOM`)
 *     and base unit size in meters.
 *   - Add, edit, and remove child ruler nodes (ratio, bias, landmark tick toggle).
 *   - Bind any ruler node directly onto a scaffold volume's X, Y, or Z scale axis.
 */

#include "export.h"
#include "godot/characters/body_plan_resource.h"

#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/tree.hpp>
#include <godot_cpp/classes/tree_item.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

namespace ideam::godot_ext {

/**
 * @brief Tier 1 domain tool panel for editing `ProportionRulerGraphResource` DAGs inside a `BodyPlanResource`.
 */
class IDEAM_SPATIAL_API ProportionRulerEditor : public godot::VBoxContainer {
    GDCLASS(ProportionRulerEditor, godot::VBoxContainer)

private:
    godot::Ref<BodyPlanResource> body_plan_;
    int selected_ruler_id_ = -1;
    bool updating_ui_      = false;
    bool ui_built_         = false;

    godot::OptionButton *unit_type_opt_ = nullptr;
    godot::SpinBox *base_unit_spin_     = nullptr;
    godot::Tree *ruler_tree_            = nullptr;

    godot::LineEdit *new_name_edit_     = nullptr;
    godot::SpinBox *ratio_spin_         = nullptr;
    godot::SpinBox *bias_spin_          = nullptr;
    godot::CheckBox *landmark_chk_      = nullptr;

    godot::OptionButton *bind_vol_opt_  = nullptr;
    godot::OptionButton *bind_axis_opt_ = nullptr;

    void _build_ui();
    void _sync_selected_ruler_fields();
    [[nodiscard]] godot::Ref<ProportionRulerGraphResource> _resolve_ruler() const;

    void _on_unit_type_selected(int p_idx);
    void _on_base_unit_changed(double p_val);
    void _on_tree_selected();
    void _on_add_ruler_pressed();
    void _on_remove_ruler_pressed();
    void _on_ratio_changed(double p_val);
    void _on_bias_changed(double p_val);
    void _on_landmark_toggled(bool p_on);
    void _on_bind_to_volume_pressed();
    void _on_plan_changed();

protected:
    static void _bind_methods();

public:
    ProportionRulerEditor();
    ~ProportionRulerEditor() override = default;

    void _ready() override;

    void set_body_plan(const godot::Ref<BodyPlanResource> &p_plan);
    [[nodiscard]] godot::Ref<BodyPlanResource> get_body_plan() const { return body_plan_; }

    void refresh_ui();
};

} // namespace ideam::godot_ext
