#include "godot/characters/ui/proportion_ruler_editor.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void ProportionRulerEditor::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_body_plan", "body_plan"), &ProportionRulerEditor::set_body_plan);
    ClassDB::bind_method(D_METHOD("get_body_plan"), &ProportionRulerEditor::get_body_plan);
    ClassDB::bind_method(D_METHOD("refresh_ui"), &ProportionRulerEditor::refresh_ui);

    ClassDB::bind_method(D_METHOD("_on_unit_type_selected", "idx"), &ProportionRulerEditor::_on_unit_type_selected);
    ClassDB::bind_method(D_METHOD("_on_base_unit_changed", "val"), &ProportionRulerEditor::_on_base_unit_changed);
    ClassDB::bind_method(D_METHOD("_on_tree_selected"), &ProportionRulerEditor::_on_tree_selected);
    ClassDB::bind_method(D_METHOD("_on_add_ruler_pressed"), &ProportionRulerEditor::_on_add_ruler_pressed);
    ClassDB::bind_method(D_METHOD("_on_remove_ruler_pressed"), &ProportionRulerEditor::_on_remove_ruler_pressed);
    ClassDB::bind_method(D_METHOD("_on_ratio_changed", "val"), &ProportionRulerEditor::_on_ratio_changed);
    ClassDB::bind_method(D_METHOD("_on_bias_changed", "val"), &ProportionRulerEditor::_on_bias_changed);
    ClassDB::bind_method(D_METHOD("_on_landmark_toggled", "on"), &ProportionRulerEditor::_on_landmark_toggled);
    ClassDB::bind_method(D_METHOD("_on_bind_to_volume_pressed"), &ProportionRulerEditor::_on_bind_to_volume_pressed);
    ClassDB::bind_method(D_METHOD("_on_plan_changed"), &ProportionRulerEditor::_on_plan_changed);
}

ProportionRulerEditor::ProportionRulerEditor() {
    set_h_size_flags(SIZE_EXPAND_FILL);
    set_v_size_flags(SIZE_EXPAND_FILL);
    add_theme_constant_override("separation", 6);
}

void ProportionRulerEditor::_ready() {
    if (!ui_built_) {
        ui_built_ = true;
        _build_ui();
    }
    refresh_ui();
}

void ProportionRulerEditor::_build_ui() {
    auto *top = memnew(godot::HBoxContainer);
    top->add_theme_constant_override("separation", 6);
    add_child(top);

    auto *u_lbl = memnew(godot::Label); u_lbl->set_text("Canon Unit:"); top->add_child(u_lbl);
    unit_type_opt_ = memnew(godot::OptionButton);
    unit_type_opt_->add_item("Head Height", 0);
    unit_type_opt_->add_item("Shoulder Height", 1);
    unit_type_opt_->add_item("Keel Length", 2);
    unit_type_opt_->add_item("Skull Length", 3);
    unit_type_opt_->add_item("Seat Height", 4);
    unit_type_opt_->add_item("Custom", 5);
    unit_type_opt_->connect("item_selected", godot::Callable(this, "_on_unit_type_selected"));
    top->add_child(unit_type_opt_);

    auto *m_lbl = memnew(godot::Label); m_lbl->set_text("Base (m):"); top->add_child(m_lbl);
    base_unit_spin_ = memnew(godot::SpinBox);
    base_unit_spin_->set_min(0.02);
    base_unit_spin_->set_max(5.0);
    base_unit_spin_->set_step(0.01);
    base_unit_spin_->connect("value_changed", godot::Callable(this, "_on_base_unit_changed"));
    top->add_child(base_unit_spin_);

    ruler_tree_ = memnew(godot::Tree);
    ruler_tree_->set_columns(4);
    ruler_tree_->set_column_titles_visible(true);
    ruler_tree_->set_column_title(0, "Ruler Node");
    ruler_tree_->set_column_title(1, "Ratio");
    ruler_tree_->set_column_title(2, "Value (m)");
    ruler_tree_->set_column_title(3, "Tick");
    ruler_tree_->set_custom_minimum_size(godot::Vector2(280.0f, 150.0f));
    ruler_tree_->set_v_size_flags(SIZE_EXPAND_FILL);
    ruler_tree_->connect("item_selected", godot::Callable(this, "_on_tree_selected"));
    add_child(ruler_tree_);

    auto *edit_row = memnew(godot::HBoxContainer);
    edit_row->add_theme_constant_override("separation", 6);
    add_child(edit_row);

    new_name_edit_ = memnew(godot::LineEdit);
    new_name_edit_->set_placeholder("new_ruler_name");
    new_name_edit_->set_h_size_flags(SIZE_EXPAND_FILL);
    edit_row->add_child(new_name_edit_);

    ratio_spin_ = memnew(godot::SpinBox);
    ratio_spin_->set_min(0.01); ratio_spin_->set_max(20.0); ratio_spin_->set_step(0.05); ratio_spin_->set_value(1.0);
    ratio_spin_->connect("value_changed", godot::Callable(this, "_on_ratio_changed"));
    edit_row->add_child(ratio_spin_);

    bias_spin_ = memnew(godot::SpinBox);
    bias_spin_->set_min(-5.0); bias_spin_->set_max(5.0); bias_spin_->set_step(0.01); bias_spin_->set_value(0.0);
    bias_spin_->connect("value_changed", godot::Callable(this, "_on_bias_changed"));
    edit_row->add_child(bias_spin_);

    landmark_chk_ = memnew(godot::CheckBox);
    landmark_chk_->set_text("Landmark");
    landmark_chk_->connect("toggled", godot::Callable(this, "_on_landmark_toggled"));
    edit_row->add_child(landmark_chk_);

    auto *add_btn = memnew(godot::Button);
    add_btn->set_text("+ Add");
    add_btn->connect("pressed", godot::Callable(this, "_on_add_ruler_pressed"));
    edit_row->add_child(add_btn);

    auto *rem_btn = memnew(godot::Button);
    rem_btn->set_text("Remove");
    rem_btn->connect("pressed", godot::Callable(this, "_on_remove_ruler_pressed"));
    edit_row->add_child(rem_btn);

    auto *bind_row = memnew(godot::HBoxContainer);
    bind_row->add_theme_constant_override("separation", 6);
    add_child(bind_row);

    auto *b_lbl = memnew(godot::Label); b_lbl->set_text("Bind Selected Ruler ->"); bind_row->add_child(b_lbl);
    bind_vol_opt_ = memnew(godot::OptionButton);
    bind_vol_opt_->set_h_size_flags(SIZE_EXPAND_FILL);
    bind_row->add_child(bind_vol_opt_);

    bind_axis_opt_ = memnew(godot::OptionButton);
    bind_axis_opt_->add_item("Scale X", 0);
    bind_axis_opt_->add_item("Scale Y", 1);
    bind_axis_opt_->add_item("Scale Z", 2);
    bind_row->add_child(bind_axis_opt_);

    auto *bind_btn = memnew(godot::Button);
    bind_btn->set_text("Bind");
    bind_btn->connect("pressed", godot::Callable(this, "_on_bind_to_volume_pressed"));
    bind_row->add_child(bind_btn);
}

godot::Ref<ProportionRulerGraphResource> ProportionRulerEditor::_resolve_ruler() const {
    if (body_plan_.is_null() || body_plan_->get_base_scaffold().is_null()) {
        return godot::Ref<ProportionRulerGraphResource>();
    }
    return body_plan_->get_base_scaffold()->get_ruler_graph();
}

void ProportionRulerEditor::set_body_plan(const godot::Ref<BodyPlanResource> &p_plan) {
    const godot::Callable cb(this, "_on_plan_changed");
    if (body_plan_.is_valid() && body_plan_->is_connected("changed", cb)) body_plan_->disconnect("changed", cb);
    body_plan_ = p_plan;
    if (body_plan_.is_valid() && !body_plan_->is_connected("changed", cb)) body_plan_->connect("changed", cb);
    selected_ruler_id_ = 0;
    refresh_ui();
}

void ProportionRulerEditor::refresh_ui() {
    auto ruler = _resolve_ruler();
    if (ruler.is_null() || !ruler_tree_) return;

    updating_ui_ = true;
    if (unit_type_opt_) unit_type_opt_->select(static_cast<int>(ruler->get_unit_type()));
    if (base_unit_spin_) base_unit_spin_->set_value(static_cast<double>(ruler->get_base_unit_meters()));

    ruler_tree_->clear();
    godot::TreeItem *root = ruler_tree_->create_item();
    ruler_tree_->set_hide_root(true);

    const godot::TypedArray<godot::Dictionary> nodes = ruler->get_all_nodes();
    godot::HashMap<int, godot::TreeItem *> items;
    for (int64_t i = 0; i < nodes.size(); ++i) {
        const godot::Dictionary d = nodes[i];
        const int id  = static_cast<int>(static_cast<int64_t>(d.get("id", i)));
        const int pid = static_cast<int>(static_cast<int64_t>(d.get("parent_id", -1)));
        godot::TreeItem *parent_item = (pid >= 0 && items.has(pid)) ? items[pid] : root;
        godot::TreeItem *item = ruler_tree_->create_item(parent_item);
        item->set_text(0, godot::String(d.get("name", "ruler")));
        item->set_text(1, godot::String::num(static_cast<double>(d.get("ratio", 1.0)), 2));
        item->set_text(2, godot::String::num(static_cast<double>(d.get("computed_value", 0.0)), 3));
        item->set_text(3, static_cast<bool>(d.get("is_landmark", false)) ? "Yes" : "-");
        item->set_metadata(0, id);
        items[id] = item;
        if (id == selected_ruler_id_) item->select(0);
    }

    if (bind_vol_opt_ && body_plan_.is_valid() && body_plan_->get_base_scaffold().is_valid()) {
        bind_vol_opt_->clear();
        auto sc = body_plan_->get_base_scaffold();
        for (int i = 0; i < sc->get_node_count(); ++i) {
            bind_vol_opt_->add_item(sc->get_node_name(i), i);
        }
    }
    updating_ui_ = false;
    _sync_selected_ruler_fields();
}

void ProportionRulerEditor::_sync_selected_ruler_fields() {
    auto ruler = _resolve_ruler();
    if (ruler.is_null() || selected_ruler_id_ < 0) return;
    const godot::TypedArray<godot::Dictionary> nodes = ruler->get_all_nodes();
    if (selected_ruler_id_ >= nodes.size()) return;
    const godot::Dictionary d = nodes[selected_ruler_id_];
    updating_ui_ = true;
    if (ratio_spin_) ratio_spin_->set_value(static_cast<double>(d.get("ratio", 1.0)));
    if (bias_spin_) bias_spin_->set_value(static_cast<double>(d.get("bias", 0.0)));
    if (landmark_chk_) landmark_chk_->set_pressed(static_cast<bool>(d.get("is_landmark", false)));
    updating_ui_ = false;
}

void ProportionRulerEditor::_on_unit_type_selected(int p_idx) {
    if (updating_ui_) return;
    if (auto ruler = _resolve_ruler(); ruler.is_valid()) {
        ruler->set_unit_type(static_cast<ProportionRulerUnitType>(p_idx));
    }
}

void ProportionRulerEditor::_on_base_unit_changed(double p_val) {
    if (updating_ui_) return;
    if (auto ruler = _resolve_ruler(); ruler.is_valid()) {
        ruler->set_base_unit_meters(static_cast<real_t>(p_val));
        refresh_ui();
    }
}

void ProportionRulerEditor::_on_tree_selected() {
    if (!ruler_tree_) return;
    if (godot::TreeItem *it = ruler_tree_->get_selected()) {
        selected_ruler_id_ = static_cast<int>(static_cast<int64_t>(it->get_metadata(0)));
        _sync_selected_ruler_fields();
    }
}

void ProportionRulerEditor::_on_add_ruler_pressed() {
    auto ruler = _resolve_ruler();
    if (ruler.is_null()) return;
    godot::String nm = new_name_edit_ ? new_name_edit_->get_text().strip_edges() : godot::String();
    if (nm.is_empty()) nm = godot::String("ruler_") + godot::String::num_int64(ruler->get_all_nodes().size());
    selected_ruler_id_ = ruler->add_ruler_node(
        nm,
        selected_ruler_id_,
        static_cast<real_t>(ratio_spin_ ? ratio_spin_->get_value() : 1.0),
        static_cast<real_t>(bias_spin_ ? bias_spin_->get_value() : 0.0),
        landmark_chk_ ? landmark_chk_->is_pressed() : false
    );
    refresh_ui();
}

void ProportionRulerEditor::_on_remove_ruler_pressed() {
    auto ruler = _resolve_ruler();
    if (ruler.is_null() || selected_ruler_id_ <= 0) return;
    if (ruler->remove_ruler_node(selected_ruler_id_)) {
        selected_ruler_id_ = std::max(0, selected_ruler_id_ - 1);
        refresh_ui();
    }
}

void ProportionRulerEditor::_on_ratio_changed(double p_val) {
    if (updating_ui_) return;
    if (auto ruler = _resolve_ruler(); ruler.is_valid() && selected_ruler_id_ >= 0) {
        ruler->set_node_ratio(selected_ruler_id_, static_cast<real_t>(p_val));
    }
}

void ProportionRulerEditor::_on_bias_changed(double p_val) {
    if (updating_ui_) return;
    if (auto ruler = _resolve_ruler(); ruler.is_valid() && selected_ruler_id_ >= 0) {
        ruler->set_node_bias(selected_ruler_id_, static_cast<real_t>(p_val));
    }
}

void ProportionRulerEditor::_on_landmark_toggled(bool p_on) {
    if (updating_ui_) return;
    if (auto ruler = _resolve_ruler(); ruler.is_valid() && selected_ruler_id_ >= 0) {
        ruler->set_node_landmark(selected_ruler_id_, p_on);
    }
}

void ProportionRulerEditor::_on_bind_to_volume_pressed() {
    if (body_plan_.is_null() || body_plan_->get_base_scaffold().is_null()) return;
    if (selected_ruler_id_ < 0 || !bind_vol_opt_ || !bind_axis_opt_) return;
    auto sc = body_plan_->get_base_scaffold();
    const int vol_id = bind_vol_opt_->get_selected_id();
    const int axis   = bind_axis_opt_->get_selected();
    sc->bind_node_ruler_axis(vol_id, axis, selected_ruler_id_, static_cast<real_t>(0.5));
}

void ProportionRulerEditor::_on_plan_changed() {
    refresh_ui();
}

} // namespace ideam::godot_ext
