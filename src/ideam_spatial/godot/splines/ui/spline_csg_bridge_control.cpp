#include "godot/splines/ui/spline_csg_bridge_control.h"

#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

namespace ideam::godot_ext {

void SplineCSGBridgeControl::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_root_csg_node", "root"), &SplineCSGBridgeControl::set_root_csg_node);
    ClassDB::bind_method(D_METHOD("get_root_csg_node"), &SplineCSGBridgeControl::get_root_csg_node);
    ClassDB::bind_method(D_METHOD("refresh_ui"), &SplineCSGBridgeControl::refresh_ui);

    ClassDB::bind_method(D_METHOD("_on_tree_item_selected"), &SplineCSGBridgeControl::_on_tree_item_selected);
    ClassDB::bind_method(D_METHOD("_on_op_selected", "index"), &SplineCSGBridgeControl::_on_op_selected);
    ClassDB::bind_method(D_METHOD("_on_blend_changed", "value"), &SplineCSGBridgeControl::_on_blend_changed);
    ClassDB::bind_method(D_METHOD("_on_enabled_toggled", "enabled"), &SplineCSGBridgeControl::_on_enabled_toggled);
    ClassDB::bind_method(D_METHOD("_on_invert_toggled", "invert"), &SplineCSGBridgeControl::_on_invert_toggled);
    ClassDB::bind_method(D_METHOD("_on_add_cage_union_pressed"), &SplineCSGBridgeControl::_on_add_cage_union_pressed);
    ClassDB::bind_method(D_METHOD("_on_add_cage_subtract_pressed"), &SplineCSGBridgeControl::_on_add_cage_subtract_pressed);
    ClassDB::bind_method(D_METHOD("_on_add_tube_union_pressed"), &SplineCSGBridgeControl::_on_add_tube_union_pressed);
    ClassDB::bind_method(D_METHOD("_on_remove_selected_pressed"), &SplineCSGBridgeControl::_on_remove_selected_pressed);
    ClassDB::bind_method(D_METHOD("_on_rebuild_pressed"), &SplineCSGBridgeControl::_on_rebuild_pressed);
    ClassDB::bind_method(D_METHOD("_on_csg_rebuilt"), &SplineCSGBridgeControl::_on_csg_rebuilt);
}

SplineCSGBridgeControl::SplineCSGBridgeControl() {
    set_h_size_flags(SIZE_EXPAND_FILL);
    set_v_size_flags(SIZE_EXPAND_FILL);
    add_theme_constant_override("separation", 6);
    _build_ui();
}

void SplineCSGBridgeControl::_build_ui() {
    auto *header = memnew(godot::HBoxContainer);
    header->add_theme_constant_override("separation", 6);
    add_child(header);

    auto *title = memnew(godot::Label);
    title->set_text("3D Spline CSG Hierarchy Workbench");
    title->set_h_size_flags(SIZE_EXPAND_FILL);
    header->add_child(title);

    auto add_btn = [&](const char *p_label, const char *p_method) {
        auto *b = memnew(godot::Button);
        b->set_text(p_label);
        b->connect("pressed", godot::Callable(this, p_method));
        header->add_child(b);
    };
    add_btn("+ Cage Union",    "_on_add_cage_union_pressed");
    add_btn("+ Cage Subtract", "_on_add_cage_subtract_pressed");
    add_btn("+ Tube Union",    "_on_add_tube_union_pressed");
    add_btn("Remove",          "_on_remove_selected_pressed");
    add_btn("Rebuild",         "_on_rebuild_pressed");

    hierarchy_tree_ = memnew(godot::Tree);
    hierarchy_tree_->set_columns(3);
    hierarchy_tree_->set_column_titles_visible(true);
    hierarchy_tree_->set_column_title(0, "Node");
    hierarchy_tree_->set_column_title(1, "Operand");
    hierarchy_tree_->set_column_title(2, "CSG Op");
    hierarchy_tree_->set_custom_minimum_size(godot::Vector2(320.0f, 160.0f));
    hierarchy_tree_->set_v_size_flags(SIZE_EXPAND_FILL);
    hierarchy_tree_->connect("item_selected", godot::Callable(this, "_on_tree_item_selected"));
    add_child(hierarchy_tree_);

    auto *props_row = memnew(godot::HBoxContainer);
    props_row->add_theme_constant_override("separation", 8);
    add_child(props_row);

    op_opt_ = memnew(godot::OptionButton);
    op_opt_->add_item("Union", CSG_SPLINE_UNION);
    op_opt_->add_item("Intersection", CSG_SPLINE_INTERSECTION);
    op_opt_->add_item("Difference", CSG_SPLINE_DIFFERENCE);
    op_opt_->add_item("XOR", CSG_SPLINE_XOR);
    op_opt_->add_item("Smooth Union", CSG_SPLINE_SMOOTH_UNION);
    op_opt_->add_item("Smooth Difference", CSG_SPLINE_SMOOTH_DIFFERENCE);
    op_opt_->connect("item_selected", godot::Callable(this, "_on_op_selected"));
    props_row->add_child(op_opt_);

    auto *blend_lbl = memnew(godot::Label);
    blend_lbl->set_text("Blend:");
    props_row->add_child(blend_lbl);

    blend_spin_ = memnew(godot::SpinBox);
    blend_spin_->set_min(0.0);
    blend_spin_->set_max(2.0);
    blend_spin_->set_step(0.01);
    blend_spin_->set_value(0.08);
    blend_spin_->connect("value_changed", godot::Callable(this, "_on_blend_changed"));
    props_row->add_child(blend_spin_);

    enabled_chk_ = memnew(godot::CheckBox);
    enabled_chk_->set_text("Enabled");
    enabled_chk_->set_pressed(true);
    enabled_chk_->connect("toggled", godot::Callable(this, "_on_enabled_toggled"));
    props_row->add_child(enabled_chk_);

    invert_chk_ = memnew(godot::CheckBox);
    invert_chk_->set_text("Invert");
    invert_chk_->connect("toggled", godot::Callable(this, "_on_invert_toggled"));
    props_row->add_child(invert_chk_);

    telemetry_lbl_ = memnew(godot::Label);
    telemetry_lbl_->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
    add_child(telemetry_lbl_);
}

CSGSplineNode3D *SplineCSGBridgeControl::_resolve_root() const {
    if (root_node_id_ == 0u) return nullptr;
    return godot::Object::cast_to<CSGSplineNode3D>(godot::ObjectDB::get_instance(root_node_id_));
}

CSGSplineNode3D *SplineCSGBridgeControl::_resolve_selected() const {
    if (selected_node_id_ == 0u) return _resolve_root();
    auto *sel = godot::Object::cast_to<CSGSplineNode3D>(godot::ObjectDB::get_instance(selected_node_id_));
    return sel ? sel : _resolve_root();
}

godot::String SplineCSGBridgeControl::_op_to_label(CSGSplineOperation p_op) {
    switch (p_op) {
        case CSG_SPLINE_UNION:             return "Union";
        case CSG_SPLINE_INTERSECTION:      return "Intersect";
        case CSG_SPLINE_DIFFERENCE:        return "Subtract";
        case CSG_SPLINE_XOR:               return "XOR";
        case CSG_SPLINE_SMOOTH_UNION:      return "Smooth Union";
        case CSG_SPLINE_SMOOTH_DIFFERENCE: return "Smooth Subtract";
    }
    return "Union";
}

void SplineCSGBridgeControl::set_root_csg_node(CSGSplineNode3D *p_root) {
    const godot::Callable cb(this, "_on_csg_rebuilt");
    if (auto *old_root = _resolve_root()) {
        if (old_root->is_connected("csg_rebuilt", cb)) old_root->disconnect("csg_rebuilt", cb);
    }
    root_node_id_     = p_root ? p_root->get_instance_id() : 0u;
    selected_node_id_ = root_node_id_;
    if (p_root && !p_root->is_connected("csg_rebuilt", cb)) {
        p_root->connect("csg_rebuilt", cb);
    }
    refresh_ui();
}

void SplineCSGBridgeControl::_populate_tree_recursive(CSGSplineNode3D *p_node, godot::TreeItem *p_parent_item) {
    if (!p_node || !hierarchy_tree_) return;

    godot::TreeItem *item = hierarchy_tree_->create_item(p_parent_item);
    item->set_text(0, p_node->get_name());
    if (p_node->get_spline_cage_resource().is_valid()) {
        item->set_text(1, "SplineCage");
    } else if (p_node->get_spline_3d_resource().is_valid()) {
        item->set_text(1, "SplineTube");
    } else if (p_node->get_surface_network_resource().is_valid()) {
        item->set_text(1, "SurfaceNet");
    } else {
        item->set_text(1, "Combiner");
    }
    item->set_text(2, p_node->get_csg_enabled() ? _op_to_label(p_node->get_csg_operation()) : "Disabled");
    item->set_metadata(0, static_cast<int64_t>(p_node->get_instance_id()));

    if (p_node->get_instance_id() == selected_node_id_) {
        item->select(0);
    }

    const int cc = p_node->get_child_count();
    for (int i = 0; i < cc; ++i) {
        if (auto *child = godot::Object::cast_to<CSGSplineNode3D>(p_node->get_child(i))) {
            _populate_tree_recursive(child, item);
        }
    }
}

void SplineCSGBridgeControl::_sync_inspector_from_selected() {
    auto *sel = _resolve_selected();
    if (!sel) return;
    updating_ui_ = true;
    if (op_opt_) op_opt_->select(static_cast<int>(sel->get_csg_operation()));
    if (blend_spin_) blend_spin_->set_value(static_cast<double>(sel->get_smooth_blend_radius()));
    if (enabled_chk_) enabled_chk_->set_pressed(sel->get_csg_enabled());
    if (invert_chk_) invert_chk_->set_pressed(sel->get_invert_volume());
    updating_ui_ = false;
}

void SplineCSGBridgeControl::_update_telemetry() {
    if (!telemetry_lbl_) return;
    auto *root = _resolve_root();
    if (!root) {
        telemetry_lbl_->set_text("No CSGSplineNode3D bound.");
        return;
    }
    const godot::AABB aabb = root->get_evaluated_aabb();
    telemetry_lbl_->set_text(
        godot::String("Leaves: ") + godot::String::num_int64(root->get_leaf_count()) +
        godot::String("  |  Postfix Ops: ") + godot::String::num_int64(root->get_op_count()) +
        godot::String("  |  AABB Size: (") +
        godot::String::num(aabb.size.x, 2) + ", " +
        godot::String::num(aabb.size.y, 2) + ", " +
        godot::String::num(aabb.size.z, 2) + ")"
    );
}

void SplineCSGBridgeControl::refresh_ui() {
    if (hierarchy_tree_) {
        hierarchy_tree_->clear();
        if (auto *root = _resolve_root()) {
            _populate_tree_recursive(root, nullptr);
        }
    }
    _sync_inspector_from_selected();
    _update_telemetry();
}

void SplineCSGBridgeControl::_on_tree_item_selected() {
    if (!hierarchy_tree_) return;
    if (godot::TreeItem *it = hierarchy_tree_->get_selected()) {
        selected_node_id_ = static_cast<uint64_t>(static_cast<int64_t>(it->get_metadata(0)));
        _sync_inspector_from_selected();
    }
}

void SplineCSGBridgeControl::_on_op_selected(int p_index) {
    if (updating_ui_) return;
    if (auto *sel = _resolve_selected()) {
        sel->set_csg_operation(static_cast<CSGSplineOperation>(p_index));
        refresh_ui();
    }
}

void SplineCSGBridgeControl::_on_blend_changed(double p_val) {
    if (updating_ui_) return;
    if (auto *sel = _resolve_selected()) {
        sel->set_smooth_blend_radius(static_cast<real_t>(p_val));
        _update_telemetry();
    }
}

void SplineCSGBridgeControl::_on_enabled_toggled(bool p_enabled) {
    if (updating_ui_) return;
    if (auto *sel = _resolve_selected()) {
        sel->set_csg_enabled(p_enabled);
        refresh_ui();
    }
}

void SplineCSGBridgeControl::_on_invert_toggled(bool p_invert) {
    if (updating_ui_) return;
    if (auto *sel = _resolve_selected()) {
        sel->set_invert_volume(p_invert);
        _update_telemetry();
    }
}

void SplineCSGBridgeControl::_on_add_cage_union_pressed() {
    auto *parent = _resolve_selected();
    if (!parent) return;
    auto *child = memnew(CSGSplineNode3D);
    child->set_name("CSGCageUnion");
    child->set_csg_operation(CSG_SPLINE_SMOOTH_UNION);
    godot::Ref<SplineCageVolumeResource> cage;
    cage.instantiate();
    child->set_spline_cage_resource(cage);
    parent->add_child(child);
    if (parent->get_owner()) child->set_owner(parent->get_owner());
    selected_node_id_ = child->get_instance_id();
    refresh_ui();
}

void SplineCSGBridgeControl::_on_add_cage_subtract_pressed() {
    auto *parent = _resolve_selected();
    if (!parent) return;
    auto *child = memnew(CSGSplineNode3D);
    child->set_name("CSGCageSubtract");
    child->set_csg_operation(CSG_SPLINE_DIFFERENCE);
    godot::Ref<SplineCageVolumeResource> cage;
    cage.instantiate();
    cage->setup_ellipsoid_cage(godot::Vector3(0.28f, 0.28f, 0.28f), 0.0f, 4, 1);
    child->set_spline_cage_resource(cage);
    parent->add_child(child);
    if (parent->get_owner()) child->set_owner(parent->get_owner());
    selected_node_id_ = child->get_instance_id();
    refresh_ui();
}

void SplineCSGBridgeControl::_on_add_tube_union_pressed() {
    auto *parent = _resolve_selected();
    if (!parent) return;
    auto *child = memnew(CSGSplineNode3D);
    child->set_name("CSGTubeUnion");
    child->set_csg_operation(CSG_SPLINE_SMOOTH_UNION);
    godot::Ref<Spline3DResource> sp;
    sp.instantiate();
    sp->setup_line(godot::Vector3(0.0f, -0.4f, 0.0f), godot::Vector3(0.0f, 0.4f, 0.0f), 4, CURVE_CATMULL_ROM);
    child->set_spline_3d_resource(sp);
    parent->add_child(child);
    if (parent->get_owner()) child->set_owner(parent->get_owner());
    selected_node_id_ = child->get_instance_id();
    refresh_ui();
}

void SplineCSGBridgeControl::_on_remove_selected_pressed() {
    auto *sel  = _resolve_selected();
    auto *root = _resolve_root();
    if (!sel || sel == root) return;
    if (godot::Node *parent = sel->get_parent()) {
        parent->remove_child(sel);
    }
    sel->queue_free();
    selected_node_id_ = root_node_id_;
    refresh_ui();
}

void SplineCSGBridgeControl::_on_rebuild_pressed() {
    if (auto *root = _resolve_root()) {
        root->rebuild_csg();
    }
    refresh_ui();
}

void SplineCSGBridgeControl::_on_csg_rebuilt() {
    _update_telemetry();
}

} // namespace ideam::godot_ext
