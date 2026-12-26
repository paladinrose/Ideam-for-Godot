#pragma once

/**
 * @file tool_registry.h
 * @brief Unified cross-DLL C++ singleton decoupling all five Ideam tool tiers and neutral cross-pack services.
 *
 * Manages:
 * - Tier 1 (`DomainTool`): `DomainToolDescriptor` control factories for single-plugin assets.
 * - Tier 2 (`BridgeTool`): `BridgeLauncher` cross-plugin workspace handoff launchers.
 * - Tiers 1–5 Metadata: `ToolDescriptor` catalog queryable by workflows, agents, and tutorials.
 * - Decoupled Help Bus: `ToolHelpHandler` callbacks for Help (`?`) / How-To dispatch.
 * - Neutral Service Hooks: `ToolServiceHook` capability slots breaking circular pack dependencies
 *   (e.g. `vr -> games`, `geometry <-> splines/tiles`, `cymatics <-> audio`, `audio <-> mesh`).
 *
 * Plugins register descriptors, launchers, and hooks on initialization and unregister them on
 * teardown with zero compile-time coupling between domain DLLs.
 *
 * @note Thread-safety: Must be used on the Godot main thread. Raw pointers returned by
 *       `find_descriptor*()`, `find_workspace_launcher()`, and `find_service()` are valid only
 *       until the next register/unregister/clear mutation on the corresponding table.
 */

#include "export.h"
#include "godot/tools/tool_context.h"
#include "godot/tools/tool_descriptor.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <cstdint>
#include <functional>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Tier 1 (`DomainTool`) control factory descriptor.
 *
 * Leading fields preserve positional aggregate-initializer order for concise plugin registration;
 * trailing metadata fields default cleanly for semantic tagging, tutorials, and plugin cleanup.
 */
struct DomainToolDescriptor {
    godot::StringName workspace_id;   ///< Target BridgeTool workspace (e.g. `"GeometryComposer"`).
    godot::StringName resource_class; ///< Handled Godot class name (e.g. `"Spline2DResource"`).
    godot::String sidebar_tab;        ///< Sidebar tab category (e.g. `"General"`, `"Splines"`).
    godot::String display_label;      ///< Human-readable asset type label (e.g. `"2D Spline"`).
    UpdateCommitPolicy default_policy = UPDATE_ON_COMMIT; ///< Default interactive commit policy.

    /** @brief Factory callback instantiating and binding a DomainTool `Control` for `p_asset`. */
    std::function<godot::Control *(
            const godot::Ref<godot::Resource> &p_asset,
            const godot::Ref<ToolContext> &p_context)> create_control;

    /** @brief Optional rebind callback allowing a workspace to reuse a cached `Control`. */
    std::function<void(
            godot::Control *p_control,
            const godot::Ref<godot::Resource> &p_asset,
            const godot::Ref<ToolContext> &p_context)> bind_control;

    godot::PackedStringArray semantic_tags; ///< Optional semantic rubric tags.
    godot::StringName help_topic_id;        ///< Optional Help/Tutorial topic identifier.
    godot::PackedStringArray tutorial_ids;  ///< Optional linked interactive tutorial IDs.
    godot::StringName plugin_id;            ///< Optional owning plugin/pack ID for bulk unregistration.
};

/**
 * @brief Tier 2 (`BridgeTool`) workspace handoff launcher descriptor.
 */
struct BridgeLauncher {
    godot::StringName workspace_id; ///< Workspace identifier (e.g. `"GeometryComposer"`).
    godot::String display_name;     ///< Human-readable workspace name.

    /** @brief Callback opening `p_asset` in the target BridgeTool workspace under `p_context`. */
    std::function<void(
            const godot::Ref<godot::Resource> &p_asset,
            const godot::Ref<ToolContext> &p_context)> open_asset;

    godot::PackedStringArray semantic_tags; ///< Optional semantic tags exported in tool schemas.
    godot::StringName help_topic_id;        ///< Optional Help/Tutorial topic identifier.
};

/**
 * @brief Decoupled Help / Tutorial handler registered by `IdeamTutorialsPlugin` or custom doc providers.
 */
struct ToolHelpHandler {
    godot::StringName provider_id; ///< Unique provider identifier used for replacement/unregistration.
    int32_t priority = 100;        ///< Dispatch priority (lower runs first).

    /** @brief Callback returning `true` when the handler consumes the help request. */
    std::function<bool(
            const godot::StringName &p_tool_id,
            const godot::String &p_ui_selector,
            const godot::Dictionary &p_context)> on_help_requested;
};

/**
 * @brief Neutral cross-pack capability hook registered in Tier 0 to break upward/circular DLL edges.
 */
struct ToolServiceHook {
    godot::StringName service_id;  ///< Logical capability identifier (e.g. `"games.vr_haptic"`).
    godot::StringName provider_id; ///< Owning plugin/pack identifier (e.g. `"ideam_runtime_sim"`).
    int32_t priority = 100;        ///< Dispatch priority when multiple providers register the same service (lower runs first).
    void *service_ptr = nullptr;   ///< Optional non-owning interface pointer owned by the provider DLL.

    /** @brief Optional generic invocation callback for scripted or decoupled cross-pack actions. */
    std::function<godot::Variant(
            const godot::StringName &p_action,
            const godot::Dictionary &p_args)> invoke;
};

/**
 * @brief Cross-DLL singleton registry coordinating Tier 1–5 tools, help handlers, and service hooks.
 */
class IDEAM_FOUNDATION_API ToolRegistry {
private:
    std::vector<DomainToolDescriptor> domain_descriptors_;
    std::vector<BridgeLauncher> bridge_launchers_;
    std::vector<godot::Ref<ToolDescriptor>> tool_descriptors_;
    std::vector<ToolHelpHandler> help_handlers_;
    std::vector<ToolServiceHook> service_hooks_;
    std::vector<uint64_t> dirty_external_resource_ids_;

    ToolRegistry() = default;

public:
    /** @brief Returns the process-wide `ToolRegistry` singleton owned by `ideam_foundation`. */
    static ToolRegistry &get_singleton();

    // --- Tier 1: DomainTool Control Factories ---

    /** @brief Registers or replaces a `DomainToolDescriptor` keyed by `(workspace_id, resource_class)`. */
    void register_control(DomainToolDescriptor p_descriptor);
    /** @brief Unregisters a single `(workspace_id, resource_class)` control descriptor. */
    void unregister_class(const godot::StringName &p_workspace_id, const godot::StringName &p_resource_class);
    /** @brief Unregisters all `DomainToolDescriptor` entries targeting `p_workspace_id`. */
    void unregister_workspace_controls(const godot::StringName &p_workspace_id);
    /** @brief Unregisters all `DomainToolDescriptor` entries tagged with `p_plugin_id`. */
    void unregister_plugin_controls(const godot::StringName &p_plugin_id);

    /** @brief Finds an exact `(workspace_id, resource_class)` descriptor, or `nullptr`. */
    [[nodiscard]] const DomainToolDescriptor *find_descriptor(
            const godot::StringName &p_workspace_id,
            const godot::StringName &p_resource_class) const;

    /** @brief Finds the best-matching descriptor for `p_asset` (exact class first, then `is_class()`). */
    [[nodiscard]] const DomainToolDescriptor *find_descriptor_for_resource(
            const godot::StringName &p_workspace_id,
            const godot::Ref<godot::Resource> &p_asset) const;

    /** @brief Searches across all workspaces for a descriptor handling `p_resource_class`. */
    [[nodiscard]] const DomainToolDescriptor *find_any_descriptor_for_class(
            const godot::StringName &p_resource_class) const;

    /** @brief Searches across all workspaces for a descriptor handling `p_asset`. */
    [[nodiscard]] const DomainToolDescriptor *find_any_descriptor_for_resource(
            const godot::Ref<godot::Resource> &p_asset) const;

    /** @brief Returns a read-only view of all registered `DomainToolDescriptor` entries. */
    [[nodiscard]] const std::vector<DomainToolDescriptor> &get_all_descriptors() const noexcept {
        return domain_descriptors_;
    }

    /** @brief Returns copies of all descriptors targeting `p_workspace_id`. */
    [[nodiscard]] std::vector<DomainToolDescriptor> get_descriptors_for_workspace(
            const godot::StringName &p_workspace_id) const;

    /** @brief Returns the deduplicated sidebar tab list for `p_workspace_id` in registration order. */
    [[nodiscard]] std::vector<godot::String> get_sidebar_tabs_for_workspace(
            const godot::StringName &p_workspace_id) const;

    // --- Tier 2: BridgeTool Workspace Launchers ---

    /** @brief Registers or replaces a `BridgeLauncher` keyed by `workspace_id`. */
    void register_workspace_launcher(BridgeLauncher p_launcher);
    /** @brief Unregisters the `BridgeLauncher` matching `p_workspace_id`. */
    void unregister_workspace_launcher(const godot::StringName &p_workspace_id);
    /** @brief Finds a registered `BridgeLauncher` by `p_workspace_id`, or `nullptr`. */
    [[nodiscard]] const BridgeLauncher *find_workspace_launcher(
            const godot::StringName &p_workspace_id) const;
    /** @brief Returns all registered `BridgeLauncher` entries. */
    [[nodiscard]] const std::vector<BridgeLauncher> &get_all_workspace_launchers() const noexcept {
        return bridge_launchers_;
    }
    /** @brief Invokes the launcher for `p_workspace_id` on `p_asset`, returning `true` if handled. */
    bool launch_asset_in_workspace(
            const godot::StringName &p_workspace_id,
            const godot::Ref<godot::Resource> &p_asset,
            const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>()) const;

    // --- Tiers 1–5: Unified ToolDescriptor Catalog ---

    /** @brief Registers or replaces a `ToolDescriptor` keyed by `tool_id`. */
    void register_tool_descriptor(const godot::Ref<ToolDescriptor> &p_descriptor);
    /** @brief Unregisters the `ToolDescriptor` matching `p_tool_id`. */
    void unregister_tool_descriptor(const godot::StringName &p_tool_id);
    /** @brief Unregisters all `ToolDescriptor` entries owned by `p_plugin_id`. */
    void unregister_plugin_tools(const godot::StringName &p_plugin_id);
    /** @brief Finds a registered `ToolDescriptor` by `p_tool_id`, or returns null. */
    [[nodiscard]] godot::Ref<ToolDescriptor> find_tool_descriptor(const godot::StringName &p_tool_id) const;
    /** @brief Returns all registered `ToolDescriptor` entries matching `p_tier`. */
    [[nodiscard]] std::vector<godot::Ref<ToolDescriptor>> get_tool_descriptors_by_tier(ToolTier p_tier) const;
    /** @brief Returns all registered `ToolDescriptor` entries. */
    [[nodiscard]] const std::vector<godot::Ref<ToolDescriptor>> &get_all_tool_descriptors() const noexcept {
        return tool_descriptors_;
    }
    /** @brief Exports all `ToolDescriptor` entries and `BridgeLauncher`s as JSON-compatible schema dictionaries. */
    [[nodiscard]] godot::Array export_tool_catalog_schema() const;

    // --- Cross-Tier Help / Tutorials Dispatch ---

    /** @brief Registers or replaces a `ToolHelpHandler` keyed by `provider_id`, sorted by priority. */
    void register_help_handler(ToolHelpHandler p_handler);
    /** @brief Unregisters the `ToolHelpHandler` matching `p_provider_id`. */
    void unregister_help_handler(const godot::StringName &p_provider_id);
    /** @brief Dispatches a help request through priority-ordered handlers; returns `true` if consumed. */
    bool dispatch_help_request(
            const godot::StringName &p_tool_id,
            const godot::String &p_ui_selector,
            const godot::Dictionary &p_context = godot::Dictionary()) const;

    // --- Neutral Cross-Pack Service Hooks ---

    /** @brief Registers or replaces a `ToolServiceHook` keyed by `(service_id, provider_id)`, sorted by priority. */
    void register_service(ToolServiceHook p_hook);
    /** @brief Unregisters a `ToolServiceHook` matching `(p_service_id, p_provider_id)`. */
    void unregister_service(const godot::StringName &p_service_id, const godot::StringName &p_provider_id);
    /** @brief Unregisters all `ToolServiceHook` entries owned by `p_provider_id`. */
    void unregister_provider_services(const godot::StringName &p_provider_id);
    /** @brief Returns the highest-priority `ToolServiceHook` matching `p_service_id`, or `nullptr`. */
    [[nodiscard]] const ToolServiceHook *find_service(const godot::StringName &p_service_id) const;
    /** @brief Returns copies of all `ToolServiceHook` entries matching `p_service_id` in priority order. */
    [[nodiscard]] std::vector<ToolServiceHook> get_services(const godot::StringName &p_service_id) const;
    /** @brief Invokes the highest-priority `ToolServiceHook` for `p_service_id`, or returns nil `Variant`. */
    godot::Variant invoke_service(
            const godot::StringName &p_service_id,
            const godot::StringName &p_action,
            const godot::Dictionary &p_args = godot::Dictionary()) const;

    /** @brief Unregisters controls, tool descriptors, help handlers, and service hooks owned by `p_plugin_id`. */
    void unregister_all_for_plugin(const godot::StringName &p_plugin_id);

    // --- Dirty External Resource Auto-Save Tracking (Editor Only) ---

    /** @brief Records a standalone external resource (`res://` / `user://`, no `::`) as dirty for `_save_external_data()`. */
    void mark_external_resource_dirty(const godot::Ref<godot::Resource> &p_resource);
    /** @brief Clears a previously marked external resource from the dirty set (e.g. after explicit save). */
    void clear_external_resource_dirty(const godot::Ref<godot::Resource> &p_resource);
    /** @brief Saves all live dirty external resources via `ResourceSaver` and clears the dirty set. */
    int save_dirty_external_resources();

    /** @brief Clears all registry tables during module teardown. */
    void clear();
};

} // namespace ideam::godot_ext
