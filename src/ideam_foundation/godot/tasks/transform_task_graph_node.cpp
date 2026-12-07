#ifdef TOOLS_ENABLED

#include "godot/tasks/transform_task_graph_node.h"
#include "godot/tasks/task_graph_node_helpers.h"
#include "core/tasks/registration/ideam_task_registry.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>

using namespace godot;

namespace ideam::godot_ext {

void TransformTaskGraphNode::_bind_methods() {
    ClassDB::bind_method(D_METHOD("get_transform_task_resource"), &TransformTaskGraphNode::get_transform_task_resource);
    ClassDB::bind_method(D_METHOD("get_logic_id"), &TransformTaskGraphNode::get_logic_id);

    ClassDB::bind_method(D_METHOD("_on_view_selected", "index"), &TransformTaskGraphNode::_on_view_selected);
    ClassDB::bind_method(D_METHOD("_on_strategy_selected", "index"), &TransformTaskGraphNode::_on_strategy_selected);
    ClassDB::bind_method(D_METHOD("_on_type_selected", "index"), &TransformTaskGraphNode::_on_type_selected);
}

void TransformTaskGraphNode::_rebuild_dynamic_ui() {
    TaskGraphNode::_rebuild_dynamic_ui();
    if (!custom_parameters_container) {
        return;
    }

    view_dropdown = memnew(OptionButton);
    strategy_dropdown = memnew(OptionButton);
    type_dropdown = memnew(OptionButton);

    task_ui_helpers::populate_view_dropdown(view_dropdown);
    task_ui_helpers::populate_strategy_dropdown(strategy_dropdown);
    task_ui_helpers::populate_type_dropdown(type_dropdown);

    custom_parameters_container->add_child(view_dropdown);
    custom_parameters_container->add_child(strategy_dropdown);
    custom_parameters_container->add_child(type_dropdown);

    view_dropdown->connect("item_selected", Callable(this, "_on_view_selected"));
    strategy_dropdown->connect("item_selected", Callable(this, "_on_strategy_selected"));
    type_dropdown->connect("item_selected", Callable(this, "_on_type_selected"));

    const Ref<TransformTaskResource> res = get_transform_task_resource();
    if (res.is_valid()) {
        view_dropdown->select(res->get_view_id());
        strategy_dropdown->select(res->get_strategy_id());
        type_dropdown->select(res->get_type_id());
    }

    _update_matrix_guardrails();

    const int current_idx = type_dropdown->get_selected();
    if (current_idx >= 0 && type_dropdown->is_item_disabled(current_idx)) {
        for (int i = 0; i < type_dropdown->get_item_count(); ++i) {
            if (!type_dropdown->is_item_disabled(i)) {
                type_dropdown->select(i);
                if (res.is_valid()) {
                    const int valid_id = type_dropdown->get_item_id(i);
                    res->set_type_id(valid_id);
                    emit_property_changed(StringName("type_id"), valid_id);
                }
                _update_matrix_guardrails();
                break;
            }
        }
    }

    const StringName domain = res.is_valid() ? res->get_plugin_domain() : StringName("Core");
    const Dictionary matrix = core::IdeamTaskRegistry::get_ui_transform_matrix(domain);
    const String logic_str = String::num_int64(get_logic_id());
    if (matrix.has(logic_str)) {
        const Dictionary logic_def = matrix[logic_str];
        if (logic_def.has("properties")) {
            _rebuild_logic_inspector(logic_def["properties"]);
        }
    }
}

uint64_t TransformTaskGraphNode::_calculate_flat_index() const {
    if (!view_dropdown || !strategy_dropdown || !type_dropdown) {
        return 0;
    }

    const uint32_t v_id = static_cast<uint32_t>(view_dropdown->get_selected_id());
    const uint32_t s_id = static_cast<uint32_t>(strategy_dropdown->get_selected_id());
    const uint32_t t_id = static_cast<uint32_t>(type_dropdown->get_selected_id());
    return core::TaskMatrixStrides::flat_index_3d(v_id, s_id, t_id);
}

void TransformTaskGraphNode::_update_matrix_guardrails() {
    if (!view_dropdown || !strategy_dropdown || !type_dropdown) {
        return;
    }

    const Ref<TransformTaskResource> res = get_transform_task_resource();
    const StringName domain = res.is_valid() ? res->get_plugin_domain() : StringName("Core");
    const Dictionary matrix = core::IdeamTaskRegistry::get_ui_transform_matrix(domain);
    const String logic_str = String::num_int64(get_logic_id());
    if (!matrix.has(logic_str)) {
        return;
    }

    const Dictionary logic_def = matrix[logic_str];
    if (!logic_def.has("valid_combinations")) {
        return;
    }

    const PackedInt64Array valid_hashes = logic_def["valid_combinations"];
    const uint32_t current_v = static_cast<uint32_t>(view_dropdown->get_selected_id());
    const uint32_t current_s = static_cast<uint32_t>(strategy_dropdown->get_selected_id());
    const uint32_t current_t = static_cast<uint32_t>(type_dropdown->get_selected_id());

    auto is_valid = [&](uint64_t hash) -> bool {
        for (int i = 0; i < valid_hashes.size(); ++i) {
            if (static_cast<uint64_t>(valid_hashes[i]) == hash) {
                return true;
            }
        }
        return false;
    };

    const bool is_current_selection_valid = is_valid(_calculate_flat_index());

    for (int v = 0; v < view_dropdown->get_item_count(); ++v) {
        view_dropdown->set_item_disabled(v, !is_valid(core::TaskMatrixStrides::flat_index_3d(static_cast<uint32_t>(v), current_s, current_t)));
    }
    for (int s = 0; s < strategy_dropdown->get_item_count(); ++s) {
        strategy_dropdown->set_item_disabled(s, !is_valid(core::TaskMatrixStrides::flat_index_3d(current_v, static_cast<uint32_t>(s), current_t)));
    }
    for (int t = 0; t < type_dropdown->get_item_count(); ++t) {
        type_dropdown->set_item_disabled(t, !is_valid(core::TaskMatrixStrides::flat_index_3d(current_v, current_s, static_cast<uint32_t>(t))));
    }

    set_error_state(!is_current_selection_valid);
}

Ref<TransformTaskResource> TransformTaskGraphNode::get_transform_task_resource() const {
    return Object::cast_to<TransformTaskResource>(get_task_node_resource().ptr());
}

uint32_t TransformTaskGraphNode::get_logic_id() const {
    const Ref<TransformTaskResource> res = get_transform_task_resource();
    return res.is_valid() ? res->get_logic_id() : 0u;
}

void TransformTaskGraphNode::_on_view_selected(int p_index) {
    if (const Ref<TransformTaskResource> res = get_transform_task_resource(); res.is_valid()) {
        res->set_view_id(p_index);
        emit_property_changed(StringName("view_id"), p_index);
    }
}

void TransformTaskGraphNode::_on_strategy_selected(int p_index) {
    if (const Ref<TransformTaskResource> res = get_transform_task_resource(); res.is_valid()) {
        res->set_strategy_id(p_index);
        emit_property_changed(StringName("strategy_id"), p_index);
    }
}

void TransformTaskGraphNode::_on_type_selected(int p_index) {
    if (const Ref<TransformTaskResource> res = get_transform_task_resource(); res.is_valid()) {
        res->set_type_id(p_index);
        emit_property_changed(StringName("type_id"), p_index);
    }
    _rebuild_dynamic_ui();
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
