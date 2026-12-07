#ifdef TOOLS_ENABLED

#include "godot/tasks/query_task_graph_node.h"
#include "godot/tasks/task_graph_node_helpers.h"
#include "core/tasks/registration/ideam_task_registry.h"

#include <godot_cpp/classes/h_separator.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>

using namespace godot;

namespace ideam::godot_ext {

void QueryTaskGraphNode::_bind_methods() {
    ClassDB::bind_method(D_METHOD("get_query_task_resource"), &QueryTaskGraphNode::get_query_task_resource);
    ClassDB::bind_method(D_METHOD("get_logic_id"), &QueryTaskGraphNode::get_logic_id);

    ClassDB::bind_method(D_METHOD("_on_op_selected", "index"), &QueryTaskGraphNode::_on_op_selected);
    ClassDB::bind_method(D_METHOD("_on_view_selected", "index"), &QueryTaskGraphNode::_on_view_selected);
    ClassDB::bind_method(D_METHOD("_on_strategy_selected", "index"), &QueryTaskGraphNode::_on_strategy_selected);
    ClassDB::bind_method(D_METHOD("_on_type_selected", "index"), &QueryTaskGraphNode::_on_type_selected);
}

void QueryTaskGraphNode::_rebuild_dynamic_ui() {
    TaskGraphNode::_rebuild_dynamic_ui();
    if (!custom_parameters_container) {
        return;
    }

    Label* op_label = memnew(Label);
    op_label->set_text("Operational Topology");
    op_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
    custom_parameters_container->add_child(op_label);

    op_dropdown = memnew(OptionButton);
    task_ui_helpers::populate_query_op_dropdown(op_dropdown);
    custom_parameters_container->add_child(op_dropdown);

    custom_parameters_container->add_child(memnew(HSeparator));

    view_dropdown = memnew(OptionButton);
    strategy_dropdown = memnew(OptionButton);
    type_dropdown = memnew(OptionButton);

    task_ui_helpers::populate_view_dropdown(view_dropdown);
    task_ui_helpers::populate_strategy_dropdown(strategy_dropdown);
    task_ui_helpers::populate_type_dropdown(type_dropdown);

    custom_parameters_container->add_child(view_dropdown);
    custom_parameters_container->add_child(strategy_dropdown);
    custom_parameters_container->add_child(type_dropdown);

    op_dropdown->connect("item_selected", Callable(this, "_on_op_selected"));
    view_dropdown->connect("item_selected", Callable(this, "_on_view_selected"));
    strategy_dropdown->connect("item_selected", Callable(this, "_on_strategy_selected"));
    type_dropdown->connect("item_selected", Callable(this, "_on_type_selected"));

    const Ref<QueryTaskResource> res = get_query_task_resource();
    if (res.is_valid()) {
        op_dropdown->select(res->get_op_id());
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
    const Dictionary matrix = core::IdeamTaskRegistry::get_ui_query_matrix(domain);
    const String logic_str = String::num_int64(get_logic_id());
    if (matrix.has(logic_str)) {
        const Dictionary logic_def = matrix[logic_str];
        if (logic_def.has("properties")) {
            _rebuild_logic_inspector(logic_def["properties"]);
        }
    }

    _rebuild_ports();
}

void QueryTaskGraphNode::_rebuild_ports() {
    constexpr int port_anchor_index = 0;

    set_slot(port_anchor_index, false, 0, Color(1.0f, 1.0f, 1.0f), false, 0, Color(1.0f, 1.0f, 1.0f));
    input_port_signatures.clear();
    output_port_signatures.clear();

    const Ref<QueryTaskResource> res = get_query_task_resource();
    const StringName domain = res.is_valid() ? res->get_plugin_domain() : StringName("Core");
    const Dictionary matrix = core::IdeamTaskRegistry::get_ui_query_matrix(domain);
    const String logic_str = String::num_int64(get_logic_id());
    if (!matrix.has(logic_str) || !op_dropdown) {
        return;
    }

    const Dictionary logic_def = matrix[logic_str];

    int input_type = 0;
    int output_type = 0;
    Color input_color(0.8f, 0.8f, 0.8f);
    Color output_color(0.8f, 0.8f, 0.8f);
    uint32_t input_traits = TRAIT_LINEAR_ACCESS;
    uint32_t output_traits = TRAIT_LINEAR_ACCESS;
    auto input_layout = core::BufferLayoutType::FLAT;
    auto output_layout = core::BufferLayoutType::FLAT;

    const int current_op = op_dropdown->get_selected_id();

    if (logic_def.has("port_overrides")) {
        const Dictionary overrides = logic_def["port_overrides"];
        const String op_str = String::num_int64(current_op);
        if (overrides.has(op_str)) {
            const Dictionary op_ports = overrides[op_str];
            if (op_ports.has("input_type")) input_type = op_ports["input_type"];
            if (op_ports.has("input_color")) input_color = op_ports["input_color"];
            if (op_ports.has("input_traits")) input_traits = op_ports["input_traits"];
            if (op_ports.has("input_layout")) input_layout = static_cast<core::BufferLayoutType>(static_cast<int>(op_ports["input_layout"]));

            if (op_ports.has("output_type")) output_type = op_ports["output_type"];
            if (op_ports.has("output_color")) output_color = op_ports["output_color"];
            if (op_ports.has("output_traits")) output_traits = op_ports["output_traits"];
            if (op_ports.has("output_layout")) output_layout = static_cast<core::BufferLayoutType>(static_cast<int>(op_ports["output_layout"]));
        }
    } else if (current_op == 1) {
        output_type = 2;
        output_color = Color(1.0f, 0.6f, 0.2f);
        output_traits = TRAIT_NONE;
    }

    set_slot(port_anchor_index, true, input_type, input_color, true, output_type, output_color);
    register_port_signature(port_anchor_index, false, input_traits);
    register_port_signature(port_anchor_index, true, output_traits);

    update_memory_port(port_anchor_index, true, BitField<core::BufferLayoutType>(static_cast<int64_t>(input_layout)));
    update_memory_port(port_anchor_index, false, BitField<core::BufferLayoutType>(static_cast<int64_t>(output_layout)));
}

uint64_t QueryTaskGraphNode::_calculate_flat_index() const {
    if (!op_dropdown || !view_dropdown || !strategy_dropdown || !type_dropdown) {
        return 0;
    }

    const uint32_t o_id = static_cast<uint32_t>(op_dropdown->get_selected_id());
    const uint32_t v_id = static_cast<uint32_t>(view_dropdown->get_selected_id());
    const uint32_t s_id = static_cast<uint32_t>(strategy_dropdown->get_selected_id());
    const uint32_t t_id = static_cast<uint32_t>(type_dropdown->get_selected_id());
    return core::TaskMatrixStrides::flat_index_4d(o_id, v_id, s_id, t_id);
}

void QueryTaskGraphNode::_update_matrix_guardrails() {
    if (!op_dropdown || !view_dropdown || !strategy_dropdown || !type_dropdown) {
        return;
    }

    const Ref<QueryTaskResource> res = get_query_task_resource();
    const StringName domain = res.is_valid() ? res->get_plugin_domain() : StringName("Core");
    const Dictionary matrix = core::IdeamTaskRegistry::get_ui_query_matrix(domain);
    const String logic_str = String::num_int64(get_logic_id());
    if (!matrix.has(logic_str)) {
        return;
    }

    const Dictionary logic_def = matrix[logic_str];
    if (!logic_def.has("valid_combinations")) {
        return;
    }

    const PackedInt64Array valid_hashes = logic_def["valid_combinations"];
    const uint32_t current_o = static_cast<uint32_t>(op_dropdown->get_selected_id());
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

    for (int o = 0; o < op_dropdown->get_item_count(); ++o) {
        op_dropdown->set_item_disabled(o, !is_valid(core::TaskMatrixStrides::flat_index_4d(static_cast<uint32_t>(o), current_v, current_s, current_t)));
    }
    for (int v = 0; v < view_dropdown->get_item_count(); ++v) {
        view_dropdown->set_item_disabled(v, !is_valid(core::TaskMatrixStrides::flat_index_4d(current_o, static_cast<uint32_t>(v), current_s, current_t)));
    }
    for (int s = 0; s < strategy_dropdown->get_item_count(); ++s) {
        strategy_dropdown->set_item_disabled(s, !is_valid(core::TaskMatrixStrides::flat_index_4d(current_o, current_v, static_cast<uint32_t>(s), current_t)));
    }
    for (int t = 0; t < type_dropdown->get_item_count(); ++t) {
        type_dropdown->set_item_disabled(t, !is_valid(core::TaskMatrixStrides::flat_index_4d(current_o, current_v, current_s, static_cast<uint32_t>(t))));
    }

    set_error_state(!is_current_selection_valid);
}

Ref<QueryTaskResource> QueryTaskGraphNode::get_query_task_resource() const {
    return Object::cast_to<QueryTaskResource>(get_task_node_resource().ptr());
}

uint32_t QueryTaskGraphNode::get_logic_id() const {
    const Ref<QueryTaskResource> res = get_query_task_resource();
    return res.is_valid() ? res->get_logic_id() : 0u;
}

void QueryTaskGraphNode::_on_op_selected(int p_index) {
    if (const Ref<QueryTaskResource> res = get_query_task_resource(); res.is_valid()) {
        res->set_op_id(p_index);
        emit_property_changed(StringName("op_id"), p_index);
    }
    _rebuild_ports();
}

void QueryTaskGraphNode::_on_view_selected(int p_index) {
    if (const Ref<QueryTaskResource> res = get_query_task_resource(); res.is_valid()) {
        res->set_view_id(p_index);
        emit_property_changed(StringName("view_id"), p_index);
    }
}

void QueryTaskGraphNode::_on_strategy_selected(int p_index) {
    if (const Ref<QueryTaskResource> res = get_query_task_resource(); res.is_valid()) {
        res->set_strategy_id(p_index);
        emit_property_changed(StringName("strategy_id"), p_index);
    }
}

void QueryTaskGraphNode::_on_type_selected(int p_index) {
    if (const Ref<QueryTaskResource> res = get_query_task_resource(); res.is_valid()) {
        res->set_type_id(p_index);
        emit_property_changed(StringName("type_id"), p_index);
    }
    _rebuild_dynamic_ui();
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
