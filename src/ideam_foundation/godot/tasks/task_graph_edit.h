#pragma once

/**
 * @file task_graph_edit.h
 * @brief Execution-wave GraphEdit canvas validating DOD task matrix guardrails and static lints.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "core/tasks/registration/ideam_task_registry.h"
#include "godot/memory/memory_graph_edit.h"
#include "godot/tasks/task_resource.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Specialized `MemoryGraphEdit` for authoring and linting `TaskGraphResource` execution pipelines.
 */
class IDEAM_FOUNDATION_API TaskGraphEdit : public MemoryGraphEdit {
    GDCLASS(TaskGraphEdit, MemoryGraphEdit)

public:
    enum TaskCategory : uint32_t {
        CATEGORY_TRANSFORM = 0,
        CATEGORY_METADATA,
        CATEGORY_QUERY,
        CATEGORY_MANUAL
    };

    enum MenuHierarchyMode : uint32_t {
        MENU_AXIS_FIRST = 0,
        MENU_DOMAIN_FIRST = 1,
        MENU_HYBRID_AUTO = 2
    };

protected:
    struct SpawnDescriptor {
        godot::StringName plugin_domain = godot::StringName("Core");
        TaskCategory category = CATEGORY_TRANSFORM;
        uint32_t logic_id = 0;
        godot::StringName task_name;
    };

    std::vector<SpawnDescriptor> spawn_options_cache;
    uint32_t active_filter_mask = 0;
    MenuHierarchyMode menu_hierarchy_mode = MENU_HYBRID_AUTO;

    static void _bind_methods();
    void _notification(int p_what);
    void _update_theme_properties() override;

    void _style_popup_menu_recursive(
            godot::PopupMenu* p_menu,
            const godot::Ref<godot::StyleBox>& p_panel_style,
            const godot::Ref<godot::StyleBox>& p_hover_style);

    [[nodiscard]] godot::String _resolve_task_menu_path(
            const godot::String& p_axis_name,
            const godot::String& p_raw_category,
            const godot::String& p_domain_prefix,
            bool& r_is_direct_axis_item) const;

    [[nodiscard]] godot::TypedArray<godot::String> _get_new_node_types() const override;
    [[nodiscard]] virtual bool _menu_has_option(godot::PopupMenu* p_menu, const godot::String& p_option) const;

    void _spawn_node_by_type(int p_type_id) override;
    IdeamGraphNode* _create_graph_node(const godot::Ref<IdeamGraphNodeResource>& p_node_res) override;

    [[nodiscard]] bool _strategy_supports_layout(core::MemoryStrategy p_strategy, core::BufferLayoutType p_layout) const;

    void _on_node_duplicate_requested(const godot::StringName& p_node_name);
    void _on_node_delete_requested(const godot::StringName& p_node_name);

public:
    TaskGraphEdit() = default;
    ~TaskGraphEdit() override = default;

    void _ready() override;

    /** @brief Sets how right-click spawn menus nest axis, domain, and category submenus. */
    void set_menu_hierarchy_mode(int p_mode);
    /** @brief Returns the active `MenuHierarchyMode`. */
    [[nodiscard]] int get_menu_hierarchy_mode() const;

    /** @brief Evaluates static performance lints and highlights flagged nodes on the canvas. */
    godot::Array run_static_lints();
    /** @brief Clears visual lint tint highlights from all child `GraphNode` items. */
    void clear_lint_highlights();
    /** @brief Dispatches a contextual help request through `ToolRegistry`. */
    void request_help();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::TaskGraphEdit::MenuHierarchyMode);

#endif // TOOLS_ENABLED
