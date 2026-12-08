#include "godot/characters/ui/socket_joint_editor.h"

#include "godot/surfaces/spline_collider_builder.h"

#include <godot_cpp/classes/grid_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

namespace ideam::godot_ext {

void SocketJointEditor::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_body_plan", "body_plan"), &SocketJointEditor::set_body_plan);
    ClassDB::bind_method(D_METHOD("get_body_plan"), &SocketJointEditor::get_body_plan);
    ClassDB::bind_method(D_METHOD("refresh_ui"), &SocketJointEditor::refresh_ui);

    ClassDB::bind_method(D_METHOD("_on_node_selected", "index"), &SocketJointEditor::_on_node_selected);
    ClassDB::bind_method(D_METHOD("_on_option_changed", "idx"), &SocketJointEditor::_on_option_changed);
    ClassDB::bind_method(D_METHOD("_on_limit_changed", "val"), &SocketJointEditor::_on_limit_changed);
    ClassDB::bind_method(D_METHOD("_on_plan_changed"), &SocketJointEditor::_on_plan_changed);
}

SocketJointEditor::SocketJointEditor() {
    set_h_size_flags(SIZE_EXPAND_FILL);
    set_v_size_flags(SIZE_EXPAND_FILL);
    add_theme_constant_override("separation", 6);
}

void SocketJointEditor::_ready() {
    if (!ui_built_) {
        ui_built_ = true;
        _build_ui();
    }
    refresh_ui();
}

void SocketJointEditor::_build_ui() {
    node_list_ = memnew(godot::ItemList);
    node_list_->set_custom_minimum_size(godot::Vector2(260.0f, 140.0f));
    node_list_->set_v_size_flags(SIZE_EXPAND_FILL);
    node_list_->connect("item_selected", godot::Callable(this, "_on_node_selected"));
    add_child(node_list_);

    auto *grid = memnew(godot::GridContainer);
    grid->set_columns(2);
    grid->add_theme_constant_override("h_separation", 8);
    grid->add_theme_constant_override("v_separation", 4);
    add_child(grid);

    auto *m_lbl = memnew(godot::Label); m_lbl->set_text("Physics Binding:"); grid->add_child(m_lbl);
    mode_opt_ = memnew(godot::OptionButton);
    mode_opt_->add_item("None (Kinematic)", 0);
    mode_opt_->add_item("StaticWeld", 1);
    mode_opt_->add_item("PinJoint3D (Ball)", 2);
    mode_opt_->add_item("HingeJoint3D", 3);
    mode_opt_->add_item("SliderJoint3D", 4);
    mode_opt_->add_item("Generic6DOFJoint3D", 5);
    mode_opt_->add_item("ConeTwistJoint3D (Ball+Limit)", 6);
    mode_opt_->connect("item_selected", godot::Callable(this, "_on_option_changed"));
    grid->add_child(mode_opt_);

    auto *a_lbl = memnew(godot::Label); a_lbl->set_text("Primary Axis:"); grid->add_child(a_lbl);
    axis_opt_ = memnew(godot::OptionButton);
    axis_opt_->add_item("X Axis (Pitch)", 0);
    axis_opt_->add_item("Y Axis (Yaw)", 1);
    axis_opt_->add_item("Z Axis (Roll)", 2);
    axis_opt_->connect("item_selected", godot::Callable(this, "_on_option_changed"));
    grid->add_child(axis_opt_);

    auto *lo_lbl = memnew(godot::Label); lo_lbl->set_text("Lower Limit (deg):"); grid->add_child(lo_lbl);
    lower_deg_spin_ = memnew(godot::SpinBox);
    lower_deg_spin_->set_min(-180.0);
    lower_deg_spin_->set_max(180.0);
    lower_deg_spin_->set_step(1.0);
    lower_deg_spin_->connect("value_changed", godot::Callable(this, "_on_limit_changed"));
    grid->add_child(lower_deg_spin_);

    auto *hi_lbl = memnew(godot::Label); hi_lbl->set_text("Upper Limit (deg):"); grid->add_child(hi_lbl);
    upper_deg_spin_ = memnew(godot::SpinBox);
    upper_deg_spin_->set_min(-180.0);
    upper_deg_spin_->set_max(180.0);
    upper_deg_spin_->set_step(1.0);
    upper_deg_spin_->connect("value_changed", godot::Callable(this, "_on_limit_changed"));
    grid->add_child(upper_deg_spin_);

    summary_lbl_ = memnew(godot::Label);
    summary_lbl_->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
    add_child(summary_lbl_);
}

void SocketJointEditor::set_body_plan(const godot::Ref<BodyPlanResource> &p_plan) {
    const godot::Callable cb(this, "_on_plan_changed");
    if (body_plan_.is_valid() && body_plan_->is_connected("changed", cb)) body_plan_->disconnect("changed", cb);
    body_plan_ = p_plan;
    if (body_plan_.is_valid() && !body_plan_->is_connected("changed", cb)) body_plan_->connect("changed", cb);
    selected_node_id_ = 0;
    refresh_ui();
}

void SocketJointEditor::refresh_ui() {
    if (!node_list_) return;
    node_list_->clear();
    if (body_plan_.is_null() || body_plan_->get_base_scaffold().is_null()) {
        if (summary_lbl_) summary_lbl_->set_text("No BodyPlan bound.");
        return;
    }

    auto sc = body_plan_->get_base_scaffold();
    const godot::TypedArray<godot::Dictionary> nodes = sc->get_all_nodes_info();
    for (int64_t i = 0; i < nodes.size(); ++i) {
        const godot::Dictionary d = nodes[i];
        const godot::String line = godot::String(d.get("name", "Bone")) +
            godot::String("  [") + godot::String::num(static_cast<double>(d.get("joint_limit_lower_deg", -45.0)), 0) +
            godot::String("° .. ") + godot::String::num(static_cast<double>(d.get("joint_limit_upper_deg", 45.0)), 0) +
            godot::String("°]");
        node_list_->add_item(line);
    }

    if (selected_node_id_ >= 0 && selected_node_id_ < node_list_->get_item_count()) {
        node_list_->select(selected_node_id_);
    }
    _sync_fields_from_selection();

    if (summary_lbl_) {
        const auto ragdoll_descs = SplineColliderBuilder::build_ragdoll_from_scaffold(sc);
        summary_lbl_->set_text(
            godot::String("Ragdoll Ready: ") + godot::String::num_int64(ragdoll_descs.size()) +
            godot::String(" bone colliders & sockets mapped.")
        );
    }
}

void SocketJointEditor::_sync_fields_from_selection() {
    if (body_plan_.is_null() || body_plan_->get_base_scaffold().is_null()) return;
    auto sc = body_plan_->get_base_scaffold();
    if (selected_node_id_ < 0 || selected_node_id_ >= sc->get_node_count()) return;

    const godot::Dictionary d = sc->get_node_info(selected_node_id_);
    updating_ui_ = true;
    if (mode_opt_) mode_opt_->select(static_cast<int>(static_cast<int64_t>(d.get("physics_binding_mode", 3))));
    if (axis_opt_) axis_opt_->select(static_cast<int>(static_cast<int64_t>(d.get("joint_axis_index", 0))));
    if (lower_deg_spin_) lower_deg_spin_->set_value(static_cast<double>(d.get("joint_limit_lower_deg", -45.0)));
    if (upper_deg_spin_) upper_deg_spin_->set_value(static_cast<double>(d.get("joint_limit_upper_deg", 45.0)));
    updating_ui_ = false;
}

void SocketJointEditor::_apply_fields_to_scaffold() {
    if (updating_ui_ || body_plan_.is_null() || body_plan_->get_base_scaffold().is_null()) return;
    auto sc = body_plan_->get_base_scaffold();
    if (selected_node_id_ < 0 || selected_node_id_ >= sc->get_node_count()) return;

    sc->set_node_socket_config(
        selected_node_id_,
        mode_opt_ ? mode_opt_->get_selected() : 3,
        axis_opt_ ? axis_opt_->get_selected() : 0,
        static_cast<real_t>(lower_deg_spin_ ? lower_deg_spin_->get_value() : -45.0),
        static_cast<real_t>(upper_deg_spin_ ? upper_deg_spin_->get_value() : 45.0)
    );
}

void SocketJointEditor::_on_node_selected(int p_index) {
    selected_node_id_ = p_index;
    _sync_fields_from_selection();
}

void SocketJointEditor::_on_option_changed(int p_idx) {
    (void)p_idx;
    _apply_fields_to_scaffold();
}

void SocketJointEditor::_on_limit_changed(double p_val) {
    (void)p_val;
    _apply_fields_to_scaffold();
}

void SocketJointEditor::_on_plan_changed() {
    refresh_ui();
}

} // namespace ideam::godot_ext
