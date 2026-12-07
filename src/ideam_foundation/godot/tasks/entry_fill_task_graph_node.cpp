#ifdef TOOLS_ENABLED

#include "godot/tasks/entry_fill_task_graph_node.h"

#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

namespace ideam::godot_ext {

void EntryFillTaskGraphNode::_bind_methods() {
    ClassDB::bind_method(D_METHOD("_on_buffer_selected", "index"), &EntryFillTaskGraphNode::_on_buffer_selected);
}

void EntryFillTaskGraphNode::_rebuild_dynamic_ui() {
    TaskGraphNode::_rebuild_dynamic_ui();
    if (!custom_parameters_container) {
        return;
    }

    Label* label = memnew(Label);
    label->set_text("Target Buffer:");
    custom_parameters_container->add_child(label);

    buffer_dropdown = memnew(OptionButton);
    custom_parameters_container->add_child(buffer_dropdown);
    buffer_dropdown->connect("item_selected", callable_mp(this, &EntryFillTaskGraphNode::_on_buffer_selected));

    emit_signal("buffer_names_requested", this, Array());
}

void EntryFillTaskGraphNode::_on_buffer_selected(int p_index) {
    if (!buffer_dropdown) {
        return;
    }

    if (const Ref<EntryFillTaskResource> res = Object::cast_to<EntryFillTaskResource>(get_task_node_resource().ptr()); res.is_valid()) {
        res->set_target_buffer_id(p_index);
        _on_custom_param_changed("target_buffer_id", p_index);
    }
}

void EntryFillTaskGraphNode::receive_buffer_names_list(const TypedArray<StringName>& p_names) {
    if (!buffer_dropdown) {
        return;
    }

    buffer_dropdown->clear();

    const Ref<EntryFillTaskResource> res = Object::cast_to<EntryFillTaskResource>(get_task_node_resource().ptr());
    const int current_target = res.is_valid() ? res->get_target_buffer_id() : -1;

    for (int i = 0; i < p_names.size(); ++i) {
        buffer_dropdown->add_item(String(p_names[i]));
    }

    if (current_target >= 0 && current_target < buffer_dropdown->get_item_count()) {
        buffer_dropdown->select(current_target);
    } else if (buffer_dropdown->get_item_count() > 0) {
        buffer_dropdown->select(0);
        _on_buffer_selected(0);
    }
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
