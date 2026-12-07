#ifdef TOOLS_ENABLED

#include "godot/tasks/sub_graph_task_graph_node.h"
#include "godot/tasks/task_graph_resource.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

namespace ideam::godot_ext {

void SubGraphTaskGraphNode::_bind_methods() {
    ClassDB::bind_method(D_METHOD("_on_add_mapping_pressed"), &SubGraphTaskGraphNode::_on_add_mapping_pressed);
    ClassDB::bind_method(D_METHOD("_on_remove_mapping_pressed", "row_node"), &SubGraphTaskGraphNode::_on_remove_mapping_pressed);
    ClassDB::bind_method(D_METHOD("_on_mapping_changed", "index"), &SubGraphTaskGraphNode::_on_mapping_changed);
}

void SubGraphTaskGraphNode::_rebuild_dynamic_ui() {
    TaskGraphNode::_rebuild_dynamic_ui();
    if (!custom_parameters_container) {
        return;
    }

    available_buffer_ids.clear();
    available_buffer_names.clear();

    child_graph_btn = memnew(Button);
    child_graph_btn->set_text("< Select Child Graph Resource >");
    custom_parameters_container->add_child(child_graph_btn);

    mappings_foldable = memnew(FoldableContainer);
    mappings_foldable->set_title("Grant Mappings");
    custom_parameters_container->add_child(mappings_foldable);

    ScrollContainer* scroll_container = memnew(ScrollContainer);
    scroll_container->set_custom_minimum_size(Vector2(0, 150));
    mappings_foldable->add_child(scroll_container);

    mappings_list_container = memnew(VBoxContainer);
    mappings_list_container->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    scroll_container->add_child(mappings_list_container);

    Button* add_btn = memnew(Button);
    add_btn->set_text("+ New Grant Mapping");
    add_btn->connect("pressed", callable_mp(this, &SubGraphTaskGraphNode::_on_add_mapping_pressed));
    custom_parameters_container->add_child(add_btn);

    if (const Ref<SubGraphTaskResource> res = Object::cast_to<SubGraphTaskResource>(get_task_node_resource().ptr()); res.is_valid()) {
        if (const Ref<MemoryGrantResource> grant = res->get_memory_grant(); grant.is_valid()) {
            available_buffer_ids = grant->get_buffer_ids();
        }
    }

    Array request_array;
    for (int i = 0; i < available_buffer_ids.size(); ++i) {
        request_array.push_back(available_buffer_ids[i]);
    }

    emit_signal("buffer_names_requested", this, request_array);
}

void SubGraphTaskGraphNode::receive_buffer_names_list(const TypedArray<StringName>& p_names) {
    TaskGraphNode::receive_buffer_names_list(p_names);
    available_buffer_names = p_names;
    available_child_nodes.clear();

    const Ref<SubGraphTaskResource> res = Object::cast_to<SubGraphTaskResource>(get_task_node_resource().ptr());
    if (res.is_null()) {
        return;
    }

    if (const Ref<TaskGraphResource> child_res = res->get_child_graph(); child_res.is_valid()) {
        const Array waves = child_res->get_execution_waves();
        if (!waves.is_empty()) {
            available_child_nodes.assign(Array(waves[0]));
        }
    }

    const Dictionary mappings = res->get_grant_mappings();
    const Array keys = mappings.keys();
    for (int i = 0; i < keys.size(); ++i) {
        const int parent_id = keys[i];
        const StringName child_name = mappings[keys[i]];
        _add_mapping_row(parent_id, child_name);
    }
}

void SubGraphTaskGraphNode::_add_mapping_row(int p_parent_id, const StringName& p_child_node_name) {
    if (!mappings_list_container) {
        return;
    }

    HBoxContainer* row = memnew(HBoxContainer);
    mappings_list_container->add_child(row);

    OptionButton* parent_opt = memnew(OptionButton);
    parent_opt->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    row->add_child(parent_opt);

    int selected_parent_idx = -1;
    for (int i = 0; i < available_buffer_ids.size(); ++i) {
        const int b_id = available_buffer_ids[i];
        const String b_name = (i < available_buffer_names.size()) ? String(available_buffer_names[i]) : String("Invalid Buffer");
        parent_opt->add_item(b_name, b_id);
        if (b_id == p_parent_id) {
            selected_parent_idx = i;
        }
    }

    if (selected_parent_idx != -1) {
        parent_opt->select(selected_parent_idx);
    } else if (parent_opt->get_item_count() > 0) {
        parent_opt->select(0);
    }

    parent_opt->connect("item_selected", callable_mp(this, &SubGraphTaskGraphNode::_on_mapping_changed));

    OptionButton* child_opt = memnew(OptionButton);
    child_opt->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    row->add_child(child_opt);

    int selected_child_idx = -1;
    for (int i = 0; i < available_child_nodes.size(); ++i) {
        const StringName c_name = available_child_nodes[i];
        child_opt->add_item(c_name, i);
        child_opt->set_item_metadata(i, c_name);
        if (c_name == p_child_node_name) {
            selected_child_idx = i;
        }
    }

    if (selected_child_idx != -1) {
        child_opt->select(selected_child_idx);
    } else if (child_opt->get_item_count() > 0) {
        child_opt->select(0);
    }

    child_opt->connect("item_selected", callable_mp(this, &SubGraphTaskGraphNode::_on_mapping_changed));

    Control* spacer = memnew(Control);
    spacer->set_custom_minimum_size(Vector2(10, 0));
    row->add_child(spacer);

    Button* remove_btn = memnew(Button);
    remove_btn->set_text("X");
    remove_btn->connect("pressed", callable_mp(this, &SubGraphTaskGraphNode::_on_remove_mapping_pressed).bind(row));
    row->add_child(remove_btn);
}

void SubGraphTaskGraphNode::_on_add_mapping_pressed() {
    const int default_parent_id = available_buffer_ids.is_empty() ? 0 : available_buffer_ids[0];
    const StringName default_child = available_child_nodes.is_empty() ? StringName("") : static_cast<StringName>(available_child_nodes[0]);

    _add_mapping_row(default_parent_id, default_child);
    _sync_mappings_to_resource();
}

void SubGraphTaskGraphNode::_on_remove_mapping_pressed(Node* p_row) {
    if (!p_row || !mappings_list_container) {
        return;
    }
    p_row->queue_free();
    callable_mp(this, &SubGraphTaskGraphNode::_sync_mappings_to_resource).call_deferred();
}

void SubGraphTaskGraphNode::_on_mapping_changed(int /*p_index*/) {
    _sync_mappings_to_resource();
}

void SubGraphTaskGraphNode::_sync_mappings_to_resource() {
    if (!mappings_list_container) {
        return;
    }

    Dictionary mappings;
    for (int i = 0; i < mappings_list_container->get_child_count(); ++i) {
        HBoxContainer* row = Object::cast_to<HBoxContainer>(mappings_list_container->get_child(i));
        if (!row || row->is_queued_for_deletion()) {
            continue;
        }

        OptionButton* parent_opt = Object::cast_to<OptionButton>(row->get_child(0));
        OptionButton* child_opt = Object::cast_to<OptionButton>(row->get_child(1));
        if (parent_opt && child_opt) {
            const int parent_id = parent_opt->get_selected_id();
            const int child_idx = child_opt->get_selected();
            if (parent_id != -1 && child_idx != -1) {
                const StringName child_name = child_opt->get_item_metadata(child_idx);
                mappings[parent_id] = child_name;
            }
        }
    }

    _on_custom_param_changed("grant_mappings", mappings);
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
