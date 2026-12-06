#include "godot/vr/runtime_scene_tree_control.h"

#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

using namespace godot;

namespace ideam::godot_ext {

void RuntimeSceneTreeControl::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_target_root", "root"), &RuntimeSceneTreeControl::set_target_root);
    ClassDB::bind_method(D_METHOD("get_target_root"), &RuntimeSceneTreeControl::get_target_root);
    ClassDB::bind_method(D_METHOD("rebuild_tree"), &RuntimeSceneTreeControl::rebuild_tree);

    ClassDB::bind_method(D_METHOD("_on_search_changed", "text"), &RuntimeSceneTreeControl::_on_search_changed);
    ClassDB::bind_method(D_METHOD("_on_refresh_pressed"), &RuntimeSceneTreeControl::_on_refresh_pressed);
    ClassDB::bind_method(D_METHOD("_on_lines_toggled", "enabled"), &RuntimeSceneTreeControl::_on_lines_toggled);
    ClassDB::bind_method(D_METHOD("_on_xray_toggled", "xray"), &RuntimeSceneTreeControl::_on_xray_toggled);
    ClassDB::bind_method(D_METHOD("_on_tree_item_selected"), &RuntimeSceneTreeControl::_on_tree_item_selected);

    ADD_SIGNAL(MethodInfo("node_selected", PropertyInfo(Variant::OBJECT, "node", PROPERTY_HINT_NODE_TYPE, "Node")));
    ADD_SIGNAL(MethodInfo("visualizer_toggled", PropertyInfo(Variant::BOOL, "enabled")));
    ADD_SIGNAL(MethodInfo("visualizer_xray_toggled", PropertyInfo(Variant::BOOL, "xray")));
}

RuntimeSceneTreeControl::RuntimeSceneTreeControl() {
    set_h_size_flags(SIZE_EXPAND_FILL);
    set_v_size_flags(SIZE_EXPAND_FILL);
}

void RuntimeSceneTreeControl::_ready() {
    _ensure_ui();
    if (target_root_id_.is_valid()) {
        rebuild_tree();
    }
}

void RuntimeSceneTreeControl::_ensure_ui() {
    if (tree_ != nullptr) {
        return;
    }

    auto *top_bar = memnew(HBoxContainer);
    top_bar->set_h_size_flags(SIZE_EXPAND_FILL);
    add_child(top_bar);

    search_edit_ = memnew(LineEdit);
    search_edit_->set_h_size_flags(SIZE_EXPAND_FILL);
    search_edit_->set_placeholder("Filter SceneTree...");
    search_edit_->connect("text_changed", Callable(this, "_on_search_changed"));
    top_bar->add_child(search_edit_);

    refresh_btn_ = memnew(Button);
    refresh_btn_->set_text("Refresh");
    refresh_btn_->connect("pressed", Callable(this, "_on_refresh_pressed"));
    top_bar->add_child(refresh_btn_);

    auto *vis_bar = memnew(HBoxContainer);
    vis_bar->set_h_size_flags(SIZE_EXPAND_FILL);
    add_child(vis_bar);

    lines_toggle_ = memnew(CheckBox);
    lines_toggle_->set_text("3D Lines");
    lines_toggle_->set_pressed(true);
    lines_toggle_->connect("toggled", Callable(this, "_on_lines_toggled"));
    vis_bar->add_child(lines_toggle_);

    xray_toggle_ = memnew(CheckBox);
    xray_toggle_->set_text("X-Ray");
    xray_toggle_->set_pressed(true);
    xray_toggle_->connect("toggled", Callable(this, "_on_xray_toggled"));
    vis_bar->add_child(xray_toggle_);

    tree_ = memnew(Tree);
    tree_->set_h_size_flags(SIZE_EXPAND_FILL);
    tree_->set_v_size_flags(SIZE_EXPAND_FILL);
    tree_->set_columns(2);
    tree_->set_column_titles_visible(true);
    tree_->set_column_title(0, "Node");
    tree_->set_column_title(1, "Type");
    tree_->connect("item_selected", Callable(this, "_on_tree_item_selected"));
    add_child(tree_);
}

void RuntimeSceneTreeControl::set_target_root(Node *p_root) {
    target_root_id_ = p_root ? ObjectID(p_root->get_instance_id()) : ObjectID();
    rebuild_tree();
}

Node *RuntimeSceneTreeControl::get_target_root() const {
    if (target_root_id_.is_valid()) {
        return Object::cast_to<Node>(ObjectDB::get_instance(target_root_id_));
    }
    return nullptr;
}

bool RuntimeSceneTreeControl::_node_matches_filter_recursive(Node *p_node, const String &p_lower_filter) const {
    if (!p_node || p_node->has_meta("ideam_vr_internal")) {
        return false;
    }
    if (p_lower_filter.is_empty()) {
        return true;
    }

    if (String(p_node->get_name()).to_lower().contains(p_lower_filter) ||
        p_node->get_class().to_lower().contains(p_lower_filter)) {
        return true;
    }

    const int count = p_node->get_child_count();
    for (int i = 0; i < count; ++i) {
        if (_node_matches_filter_recursive(p_node->get_child(i), p_lower_filter)) {
            return true;
        }
    }
    return false;
}

void RuntimeSceneTreeControl::_populate_branch(Node *p_node, TreeItem *p_parent_item, const String &p_lower_filter) {
    if (!p_node || p_node->has_meta("ideam_vr_internal")) {
        return;
    }
    if (!p_lower_filter.is_empty() && !_node_matches_filter_recursive(p_node, p_lower_filter)) {
        return;
    }

    TreeItem *item = tree_->create_item(p_parent_item);
    item->set_text(0, String(p_node->get_name()));
    item->set_text(1, p_node->get_class());
    item->set_metadata(0, static_cast<int64_t>(p_node->get_instance_id()));

    const int count = p_node->get_child_count();
    for (int i = 0; i < count; ++i) {
        _populate_branch(p_node->get_child(i), item, p_lower_filter);
    }
}

void RuntimeSceneTreeControl::rebuild_tree() {
    _ensure_ui();
    if (!tree_) {
        return;
    }
    tree_->clear();
    Node *root = get_target_root();
    if (!root) {
        return;
    }

    const String lower_filter = search_filter_.strip_edges().to_lower();
    _populate_branch(root, nullptr, lower_filter);
}

void RuntimeSceneTreeControl::_on_search_changed(const String &p_text) {
    search_filter_ = p_text;
    rebuild_tree();
}

void RuntimeSceneTreeControl::_on_refresh_pressed() {
    rebuild_tree();
}

void RuntimeSceneTreeControl::_on_lines_toggled(bool p_enabled) {
    emit_signal("visualizer_toggled", p_enabled);
}

void RuntimeSceneTreeControl::_on_xray_toggled(bool p_xray) {
    emit_signal("visualizer_xray_toggled", p_xray);
}

void RuntimeSceneTreeControl::_on_tree_item_selected() {
    if (!tree_) {
        return;
    }
    TreeItem *item = tree_->get_selected();
    if (!item) {
        return;
    }

    const uint64_t raw_id = static_cast<uint64_t>(static_cast<int64_t>(item->get_metadata(0)));
    if (Node *target = Object::cast_to<Node>(ObjectDB::get_instance(ObjectID(raw_id)))) {
        emit_signal("node_selected", target);
    }
}

} // namespace ideam::godot_ext
