#pragma once

/**
 * @file sub_graph_task_graph_node.h
 * @brief Visual GraphNode for `SubGraphTaskResource` editing nested graph grant mappings.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/tasks/sub_graph_task_resource.h"
#include "godot/tasks/task_graph_node.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/foldable_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor UI node configuring parent buffer -> child node grant mappings for sub-graphs.
 */
class IDEAM_FOUNDATION_API SubGraphTaskGraphNode : public TaskGraphNode {
    GDCLASS(SubGraphTaskGraphNode, TaskGraphNode)

private:
    godot::Button* child_graph_btn = nullptr;
    godot::FoldableContainer* mappings_foldable = nullptr;
    godot::VBoxContainer* mappings_list_container = nullptr;

    godot::PackedInt32Array available_buffer_ids;
    godot::TypedArray<godot::StringName> available_buffer_names;
    godot::TypedArray<godot::StringName> available_child_nodes;

    void _add_mapping_row(int p_parent_id, const godot::StringName& p_child_node_name);
    void _sync_mappings_to_resource();

protected:
    static void _bind_methods();
    void _rebuild_dynamic_ui() override;

    void _on_add_mapping_pressed();
    void _on_remove_mapping_pressed(godot::Node* p_row);
    void _on_mapping_changed(int p_index);

public:
    SubGraphTaskGraphNode() = default;
    ~SubGraphTaskGraphNode() override = default;

    /** @brief Populates grant-mapping parent buffer dropdowns from manager buffer names. */
    void receive_buffer_names_list(const godot::TypedArray<godot::StringName>& p_names) override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
