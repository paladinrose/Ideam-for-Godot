#pragma once

/**
 * @file query_task_graph_node.h
 * @brief Visual GraphNode for `QueryTaskResource` operating on a 4D matrix (Op, View, Strategy, Type).
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/tasks/query_task_resource.h"
#include "godot/tasks/task_graph_node.h"

#include <godot_cpp/classes/option_button.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor UI node configuring synchronous `CULL` or deferred `ADD` query tasks.
 */
class IDEAM_FOUNDATION_API QueryTaskGraphNode : public TaskGraphNode {
    GDCLASS(QueryTaskGraphNode, TaskGraphNode)

private:
    godot::OptionButton* op_dropdown = nullptr;
    godot::OptionButton* view_dropdown = nullptr;
    godot::OptionButton* strategy_dropdown = nullptr;
    godot::OptionButton* type_dropdown = nullptr;

protected:
    static void _bind_methods();

    void _rebuild_dynamic_ui() override;
    void _update_matrix_guardrails() override;
    [[nodiscard]] uint64_t _calculate_flat_index() const override;

    void _rebuild_ports();

    void _on_op_selected(int p_index);
    void _on_view_selected(int p_index);
    void _on_strategy_selected(int p_index);
    void _on_type_selected(int p_index);

public:
    QueryTaskGraphNode() = default;
    ~QueryTaskGraphNode() override = default;

    /** @brief Returns the backing `QueryTaskResource`. */
    [[nodiscard]] godot::Ref<QueryTaskResource> get_query_task_resource() const;
    /** @brief Returns the active query logic ID. */
    [[nodiscard]] uint32_t get_logic_id() const;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
