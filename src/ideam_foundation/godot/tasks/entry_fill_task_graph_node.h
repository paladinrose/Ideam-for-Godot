#pragma once

/**
 * @file entry_fill_task_graph_node.h
 * @brief Visual GraphNode for `EntryFillTaskResource` configuring target buffer seeding.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/tasks/entry_fill_task_resource.h"
#include "godot/tasks/task_graph_node.h"

#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor UI node for selecting the target buffer filled by an `EntryFillTaskResource`.
 */
class IDEAM_FOUNDATION_API EntryFillTaskGraphNode : public TaskGraphNode {
    GDCLASS(EntryFillTaskGraphNode, TaskGraphNode)

private:
    godot::OptionButton* buffer_dropdown = nullptr;

protected:
    static void _bind_methods();
    void _rebuild_dynamic_ui() override;
    void _on_buffer_selected(int p_index);

public:
    EntryFillTaskGraphNode() = default;
    ~EntryFillTaskGraphNode() override = default;

    /** @brief Populates the target buffer selector with manager buffer names. */
    void receive_buffer_names_list(const godot::TypedArray<godot::StringName>& p_names) override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
