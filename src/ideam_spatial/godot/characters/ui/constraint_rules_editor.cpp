#include "godot/characters/ui/constraint_rules_editor.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

namespace ideam::godot_ext {

void ConstraintRulesEditor::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_body_plan", "body_plan"), &ConstraintRulesEditor::set_body_plan);
    ClassDB::bind_method(D_METHOD("get_body_plan"), &ConstraintRulesEditor::get_body_plan);
    ClassDB::bind_method(D_METHOD("refresh_ui"), &ConstraintRulesEditor::refresh_ui);

    ClassDB::bind_method(D_METHOD("_on_tab_changed", "tab"), &ConstraintRulesEditor::_on_tab_changed);
    ClassDB::bind_method(D_METHOD("_on_add_entry_pressed"), &ConstraintRulesEditor::_on_add_entry_pressed);
    ClassDB::bind_method(D_METHOD("_on_remove_entry_pressed"), &ConstraintRulesEditor::_on_remove_entry_pressed);
    ClassDB::bind_method(D_METHOD("_on_plan_changed"), &ConstraintRulesEditor::_on_plan_changed);
}

ConstraintRulesEditor::ConstraintRulesEditor() {
    set_h_size_flags(SIZE_EXPAND_FILL);
    set_v_size_flags(SIZE_EXPAND_FILL);
    add_theme_constant_override("separation", 6);
}

void ConstraintRulesEditor::_ready() {
    if (!ui_built_) {
        ui_built_ = true;
        _build_ui();
    }
    refresh_ui();
}

void ConstraintRulesEditor::_build_ui() {
    section_tabs_ = memnew(godot::TabBar);
    section_tabs_->add_tab("Parameter Bounds");
    section_tabs_->add_tab("Coupling Rules");
    section_tabs_->add_tab("Landmarks");
    section_tabs_->add_tab("Bridge Rules");
    section_tabs_->connect("tab_changed", godot::Callable(this, "_on_tab_changed"));
    add_child(section_tabs_);

    entries_list_ = memnew(godot::ItemList);
    entries_list_->set_custom_minimum_size(godot::Vector2(280.0f, 150.0f));
    entries_list_->set_v_size_flags(SIZE_EXPAND_FILL);
    add_child(entries_list_);

    auto *input_row = memnew(godot::HBoxContainer);
    input_row->add_theme_constant_override("separation", 4);
    add_child(input_row);

    field_a_edit_ = memnew(godot::LineEdit);
    field_a_edit_->set_h_size_flags(SIZE_EXPAND_FILL);
    input_row->add_child(field_a_edit_);

    field_b_edit_ = memnew(godot::LineEdit);
    field_b_edit_->set_h_size_flags(SIZE_EXPAND_FILL);
    input_row->add_child(field_b_edit_);

    val_a_spin_ = memnew(godot::SpinBox); val_a_spin_->set_min(-10.0); val_a_spin_->set_max(10.0); val_a_spin_->set_step(0.05); val_a_spin_->set_value(0.2); input_row->add_child(val_a_spin_);
    val_b_spin_ = memnew(godot::SpinBox); val_b_spin_->set_min(-10.0); val_b_spin_->set_max(10.0); val_b_spin_->set_step(0.05); val_b_spin_->set_value(0.5); input_row->add_child(val_b_spin_);
    val_c_spin_ = memnew(godot::SpinBox); val_c_spin_->set_min(-10.0); val_c_spin_->set_max(10.0); val_c_spin_->set_step(0.05); val_c_spin_->set_value(1.0); input_row->add_child(val_c_spin_);

    auto *add_btn = memnew(godot::Button);
    add_btn->set_text("+ Add");
    add_btn->connect("pressed", godot::Callable(this, "_on_add_entry_pressed"));
    input_row->add_child(add_btn);

    auto *rem_btn = memnew(godot::Button);
    rem_btn->set_text("Remove");
    rem_btn->connect("pressed", godot::Callable(this, "_on_remove_entry_pressed"));
    input_row->add_child(rem_btn);

    _update_field_placeholders();
}

void ConstraintRulesEditor::_update_field_placeholders() {
    if (!field_a_edit_ || !field_b_edit_) return;
    switch (active_tab_) {
        case 0:
            field_a_edit_->set_placeholder("param_name (e.g. chest_width)");
            field_b_edit_->set_placeholder("target_name (e.g. Thorax)");
            break;
        case 1:
            field_a_edit_->set_placeholder("source_param");
            field_b_edit_->set_placeholder("target_param");
            break;
        case 2:
            field_a_edit_->set_placeholder("landmark_name (e.g. Clavicle)");
            field_b_edit_->set_placeholder("node_id (int)");
            break;
        case 3:
        default:
            field_a_edit_->set_placeholder("bridge_name (e.g. Elbow_L)");
            field_b_edit_->set_placeholder("driving_param");
            break;
    }
}

void ConstraintRulesEditor::set_body_plan(const godot::Ref<BodyPlanResource> &p_plan) {
    const godot::Callable cb(this, "_on_plan_changed");
    if (body_plan_.is_valid() && body_plan_->is_connected("changed", cb)) body_plan_->disconnect("changed", cb);
    body_plan_ = p_plan;
    if (body_plan_.is_valid() && !body_plan_->is_connected("changed", cb)) body_plan_->connect("changed", cb);
    refresh_ui();
}

void ConstraintRulesEditor::refresh_ui() {
    if (!entries_list_) return;
    entries_list_->clear();
    if (body_plan_.is_null()) return;

    if (active_tab_ == 0) {
        const auto list = body_plan_->get_parameter_bounds_list();
        for (int64_t i = 0; i < list.size(); ++i) {
            const godot::Dictionary d = list[i];
            entries_list_->add_item(
                godot::String(d.get("name", "param")) + " -> " + godot::String(d.get("target_name", "")) +
                "  [" + godot::String::num(static_cast<double>(d.get("min_value", 0.0)), 2) +
                " .. " + godot::String::num(static_cast<double>(d.get("max_value", 1.0)), 2) + "]"
            );
        }
    } else if (active_tab_ == 1) {
        const auto list = body_plan_->get_coupling_rules_list();
        for (int64_t i = 0; i < list.size(); ++i) {
            const godot::Dictionary d = list[i];
            entries_list_->add_item(
                godot::String(d.get("source_param", "")) + " -> " + godot::String(d.get("target_param", "")) +
                "  (w=" + godot::String::num(static_cast<double>(d.get("weight", 0.5)), 2) + ")"
            );
        }
    } else if (active_tab_ == 2) {
        const auto list = body_plan_->get_topology_landmarks_list();
        for (int64_t i = 0; i < list.size(); ++i) {
            const godot::Dictionary d = list[i];
            entries_list_->add_item(
                godot::String(d.get("name", "landmark")) + "  (node #" +
                godot::String::num_int64(static_cast<int64_t>(d.get("scaffold_node_id", 0))) +
                ", uv=" + godot::String::num(static_cast<double>(d.get("u", 0.5)), 2) + "," +
                godot::String::num(static_cast<double>(d.get("v", 0.5)), 2) + ")"
            );
        }
    } else {
        const auto list = body_plan_->get_bridge_rules_list();
        for (int64_t i = 0; i < list.size(); ++i) {
            const godot::Dictionary d = list[i];
            entries_list_->add_item(
                godot::String(d.get("name", "bridge")) + "  (driver=" +
                godot::String(d.get("driving_param_name", "")) + ")"
            );
        }
    }
}

void ConstraintRulesEditor::_on_tab_changed(int p_tab) {
    active_tab_ = p_tab;
    _update_field_placeholders();
    refresh_ui();
}

void ConstraintRulesEditor::_on_add_entry_pressed() {
    if (body_plan_.is_null()) return;
    const godot::String a = field_a_edit_ ? field_a_edit_->get_text().strip_edges() : godot::String();
    const godot::String b = field_b_edit_ ? field_b_edit_->get_text().strip_edges() : godot::String();
    const real_t va = static_cast<real_t>(val_a_spin_ ? val_a_spin_->get_value() : 0.2);
    const real_t vb = static_cast<real_t>(val_b_spin_ ? val_b_spin_->get_value() : 0.5);
    const real_t vc = static_cast<real_t>(val_c_spin_ ? val_c_spin_->get_value() : 1.0);

    if (active_tab_ == 0) {
        body_plan_->add_parameter_bound(a.is_empty() ? "custom_param" : a, 1, b, va, vb, vc, 1);
    } else if (active_tab_ == 1) {
        body_plan_->add_coupling_rule(a.is_empty() ? "param_a" : a, b.is_empty() ? "param_b" : b, vb);
    } else if (active_tab_ == 2) {
        const int nid = b.is_valid_int() ? static_cast<int>(b.to_int()) : 0;
        body_plan_->add_topology_landmark(a.is_empty() ? "Landmark" : a, nid, va, vb, 0.0f, 1, 0.25f);
    } else {
        body_plan_->add_bridge_rule(a.is_empty() ? "Bridge" : a, 0, 1, b.is_empty() ? "flex" : b, vb, vc);
    }
    refresh_ui();
}

void ConstraintRulesEditor::_on_remove_entry_pressed() {
    if (body_plan_.is_null() || !entries_list_) return;
    const godot::PackedInt32Array sel = entries_list_->get_selected_items();
    if (sel.is_empty()) return;
    const int idx = sel[0];

    if (active_tab_ == 0) {
        body_plan_->remove_parameter_bound(idx);
    } else if (active_tab_ == 1) {
        body_plan_->remove_coupling_rule(idx);
    } else if (active_tab_ == 2) {
        const auto list = body_plan_->get_topology_landmarks_list();
        if (idx >= 0 && idx < list.size()) {
            const godot::Dictionary d = list[idx];
            body_plan_->remove_topology_landmark(static_cast<int>(static_cast<int64_t>(d.get("id", idx))));
        }
    } else {
        const auto list = body_plan_->get_bridge_rules_list();
        if (idx >= 0 && idx < list.size()) {
            const godot::Dictionary d = list[idx];
            body_plan_->remove_bridge_rule(static_cast<int>(static_cast<int64_t>(d.get("id", idx))));
        }
    }
    refresh_ui();
}

void ConstraintRulesEditor::_on_plan_changed() {
    refresh_ui();
}

} // namespace ideam::godot_ext
