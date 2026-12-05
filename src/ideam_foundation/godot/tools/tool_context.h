#pragma once

/**
 * @file tool_context.h
 * @brief Shared session context across all five Ideam tool tiers.
 *
 * Centralizes:
 * - `UpdateCommitPolicy`: Interactive data update cadence (`UPDATE_IMMEDIATE`,
 *   `UPDATE_ON_COMMIT` [default], `UPDATE_EXPLICIT_TRIGGER`).
 * - Shared `IdeamUndoRedo` bridge (`EditorUndoRedoManager` + runtime `UndoRedo`).
 * - Synchronized 2D `Theme` and 3D `Theme3DResource` for UI and diegetic gizmo styling.
 * - Active asset tracking and dirty-state flags for Bridge/Workflow orchestration.
 * - Scoped `SmartToolProfile` override stack so `WorkflowTool`s can temporarily override
 *   `SmartTool` preferences without mutating global user settings.
 * - Active semantic rubric slot (opaque `Resource` to prevent upward coupling).
 * - Cross-tier Help / Tutorial dispatch bus (`request_help` / `help_requested`).
 *
 * @note Thread-safety: `ToolContext` is a `godot::RefCounted` object emitting Godot signals;
 *       all calls and mutations must occur on the Godot main thread.
 */

#include "export.h"
#include "godot/controls/style_3d_resource.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#endif

#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Controls when interactive DomainTool UI controls write back to underlying data objects
 *        and whether heavy downstream pipelines rebuild automatically.
 */
enum UpdateCommitPolicy : int32_t {
    UPDATE_IMMEDIATE        = 0, ///< Mutate underlying `Resource` live during drag/edit.
    UPDATE_ON_COMMIT        = 1, ///< Preview visually during drag; commit one Undo/Redo action on release.
    UPDATE_EXPLICIT_TRIGGER = 2  ///< Commit local edits on release; mark heavy downstream pipelines dirty.
};

/**
 * @brief Shared session state passed across Tier 1–5 tools, workspaces, and orchestrators.
 */
class IDEAM_FOUNDATION_API ToolContext : public godot::RefCounted {
    GDCLASS(ToolContext, godot::RefCounted)

private:
    struct StringNameHash {
        size_t operator()(const godot::StringName &p_key) const noexcept {
            return static_cast<size_t>(p_key.hash());
        }
    };

    godot::Ref<IdeamUndoRedo> undo_redo_;
    godot::Ref<godot::Theme> active_theme_;
    int active_theme_index_                  = 0;
    godot::Ref<Theme3DResource> active_theme_3d_;
    UpdateCommitPolicy update_commit_policy_ = UPDATE_ON_COMMIT;
    godot::Ref<godot::Resource> active_asset_;
    std::unordered_set<uint64_t> dirty_asset_ids_;

    // Scoped Tier 4 (WorkflowTool) -> Tier 3 (SmartTool) preference override stack.
    std::unordered_map<godot::StringName, std::vector<godot::Ref<godot::Resource>>, StringNameHash>
            preference_override_stacks_;

    // Optional Tier 5/4 active semantic rubric (`SemanticStyleRubric` or Tier 3 `SemanticTagSetResource`).
    godot::Ref<godot::Resource> active_rubric_;

protected:
    static void _bind_methods();

public:
    /** @brief Initializes the session context with a default `IdeamUndoRedo` instance. */
    ToolContext();
    ~ToolContext() override = default;

    // --- Undo / Redo Bridge ---

    /** @brief Replaces the active `IdeamUndoRedo` wrapper (instantiates a fresh one if null). */
    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo);
    /** @brief Returns the shared `IdeamUndoRedo` wrapper. */
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const { return undo_redo_; }

#ifdef TOOLS_ENABLED
    /**
     * @brief Attaches the editor's `EditorUndoRedoManager` to the shared `IdeamUndoRedo` bridge.
     * @param p_manager Non-owning editor undo/redo manager pointer (may be `nullptr`).
     */
    void set_editor_undo_redo(godot::EditorUndoRedoManager *p_manager);
#endif

    // --- 2D & 3D Theme Synchronization ---

    /**
     * @brief Sets the active 2D Godot `Theme` and emits `theme_changed`.
     * @param p_theme Target 2D UI theme.
     * @param p_index Registry/selector index associated with `p_theme`.
     */
    void set_active_theme(const godot::Ref<godot::Theme> &p_theme, int p_index = 0);
    /** @brief Returns the active 2D Godot `Theme`. */
    [[nodiscard]] godot::Ref<godot::Theme> get_active_theme() const { return active_theme_; }
    /** @brief Returns the active 2D theme index. */
    [[nodiscard]] int get_active_theme_index() const noexcept { return active_theme_index_; }

    /**
     * @brief Sets the active 3D `Theme3DResource` for diegetic gizmos/workspaces and emits `theme_3d_changed`.
     * @param p_theme_3d Target `Theme3DResource` instance.
     */
    void set_active_theme_3d(const godot::Ref<Theme3DResource> &p_theme_3d);
    /** @brief Returns the active 3D `Theme3DResource`. */
    [[nodiscard]] godot::Ref<Theme3DResource> get_active_theme_3d() const { return active_theme_3d_; }

    // --- Update Commit Policy ---

    /** @brief Sets the interactive commit cadence policy and emits `update_policy_changed`. */
    void set_update_commit_policy(UpdateCommitPolicy p_policy);
    /** @brief Returns the current `UpdateCommitPolicy`. */
    [[nodiscard]] UpdateCommitPolicy get_update_commit_policy() const noexcept {
        return update_commit_policy_;
    }

    // --- Active Asset & Dirty Tracking ---

    /** @brief Sets the currently focused `Resource` asset and emits `active_asset_changed`. */
    void set_active_asset(const godot::Ref<godot::Resource> &p_asset);
    /** @brief Returns the currently focused `Resource` asset. */
    [[nodiscard]] godot::Ref<godot::Resource> get_active_asset() const { return active_asset_; }

    /**
     * @brief Updates dirty status for `p_asset` and emits `asset_dirty_changed` on state transitions.
     * @param p_asset Target asset resource.
     * @param p_dirty `true` to mark dirty; `false` to clear.
     */
    void mark_asset_dirty(const godot::Ref<godot::Resource> &p_asset, bool p_dirty = true);
    /** @brief Returns `true` if `p_asset` is currently flagged dirty. */
    [[nodiscard]] bool is_asset_dirty(const godot::Ref<godot::Resource> &p_asset) const;
    /** @brief Returns `true` if any tracked asset is flagged dirty. */
    [[nodiscard]] bool has_any_dirty_assets() const noexcept { return !dirty_asset_ids_.empty(); }
    /** @brief Clears all dirty asset flags without emitting per-asset signals. */
    void clear_all_dirty();

    // --- Explicit Pipeline Trigger Bus (Heavy / Workflow Operations) ---

    /**
     * @brief Emits `explicit_rebuild_requested` for heavy downstream pipelines under `UPDATE_EXPLICIT_TRIGGER`.
     * @param p_asset Asset requiring rebuild.
     * @param p_reason Optional diagnostic reason string.
     */
    void request_explicit_rebuild(const godot::Ref<godot::Resource> &p_asset, const godot::String &p_reason = "");

    // --- Scoped SmartTool Preference Override Stack (WorkflowTool -> SmartTool) ---

    /**
     * @brief Pushes a temporary `SmartToolProfile` override onto the stack for `p_tool_id`.
     * @param p_tool_id Target `SmartTool` identifier.
     * @param p_profile Override profile resource.
     */
    void push_preference_override(const godot::StringName &p_tool_id, const godot::Ref<godot::Resource> &p_profile);
    /** @brief Pops the top `SmartToolProfile` override for `p_tool_id` and emits `preference_override_changed`. */
    void pop_preference_override(const godot::StringName &p_tool_id);
    /** @brief Returns the active (top-of-stack) override resource for `p_tool_id`, or null. */
    [[nodiscard]] godot::Ref<godot::Resource> get_preference_override(const godot::StringName &p_tool_id) const;
    /** @brief Returns `true` if `p_tool_id` currently has an active preference override. */
    [[nodiscard]] bool has_preference_override(const godot::StringName &p_tool_id) const;
    /** @brief Clears all scoped preference override stacks. */
    void clear_preference_overrides();

    // --- Active Semantic Rubric (WorkflowTool / AgentTool) ---

    /** @brief Sets the active semantic rubric resource and emits `active_rubric_changed`. */
    void set_active_rubric(const godot::Ref<godot::Resource> &p_rubric);
    /** @brief Returns the active semantic rubric resource. */
    [[nodiscard]] godot::Ref<godot::Resource> get_active_rubric() const { return active_rubric_; }

    // --- Cross-Tier Help / Tutorials Bus ---

    /**
     * @brief Emits `help_requested` and dispatches through `ToolRegistry::dispatch_help_request()`.
     * @param p_tool_id Tool or help topic identifier.
     * @param p_ui_selector Optional `ideam_ui_selector` metadata key for spotlight targeting.
     * @param p_context Optional supplemental context dictionary.
     * @return `true` if a registered `ToolHelpHandler` consumed the request.
     */
    bool request_help(
            const godot::StringName &p_tool_id,
            const godot::String &p_ui_selector = "",
            const godot::Dictionary &p_context = godot::Dictionary());
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::UpdateCommitPolicy);
