#pragma once

/**
 * @file metadata_task_graph_node.h
 * @brief Visual GraphNode for `MetadataTaskResource` editing a 3D matrix (View, Strategy, Type).
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/tasks/metadata_task_resource.h"
#include "godot/tasks/task_graph_node.h"

#include <godot_cpp/classes/option_button.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor UI node for configuring 3D-matrix DOD metadata/partitioning tasks.
 */
class IDEAM_FOUNDATION_API MetadataTaskGraphNode : public TaskGraphNode {
    GDCLASS(MetadataTaskGraphNode, TaskGraphNode)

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
    MetadataTaskGraphNode() = default;
    ~MetadataTaskGraphNode() override = default;

    /** @brief Returns the backing `MetadataTaskResource`. */
    [[nodiscard]] godot::Ref<MetadataTaskResource> get_metadata_task_resource() const;
    /** @brief Returns the active metadata logic ID. */
    [[nodiscard]] uint32_t get_logic_id() const;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
