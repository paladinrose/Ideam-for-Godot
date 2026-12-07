#pragma once

/**
 * @file transform_task_graph_node.h
 * @brief Visual GraphNode for `TransformTaskResource` editing a 3D matrix (View, Strategy, Type).
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/tasks/task_graph_node.h"
#include "godot/tasks/transform_task_resource.h"

#include <godot_cpp/classes/option_button.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor UI node configuring 3D-matrix DOD transform kernels.
 */
class IDEAM_FOUNDATION_API TransformTaskGraphNode : public TaskGraphNode {
    GDCLASS(TransformTaskGraphNode, TaskGraphNode)

private:
    godot::OptionButton* view_dropdown = nullptr;
    godot::OptionButton* strategy_dropdown = nullptr;
    godot::OptionButton* type_dropdown = nullptr;

protected:
    static void _bind_methods();

    void _rebuild_dynamic_ui() override;
    void _update_matrix_guardrails() override;
    [[nodiscard]] uint64_t _calculate_flat_index() const override;

    void _on_view_selected(int p_index);
    void _on_strategy_selected(int p_index);
    void _on_type_selected(int p_index);

public:
    TransformTaskGraphNode() = default;
    ~TransformTaskGraphNode() override = default;

    /** @brief Returns the backing `TransformTaskResource`. */
    [[nodiscard]] godot::Ref<TransformTaskResource> get_transform_task_resource() const;
    /** @brief Returns the active transform logic ID. */
    [[nodiscard]] uint32_t get_logic_id() const;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
