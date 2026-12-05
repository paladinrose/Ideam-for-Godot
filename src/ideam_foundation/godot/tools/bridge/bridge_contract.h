#pragma once

/**
 * @file bridge_contract.h
 * @brief Formal Tier 2 (`BridgeTool`) cross-plugin contribution and handoff protocol.
 *
 * Generalizes plugin contributions so any BridgeTool workspace (`ProjectWorkspace`,
 * `GeometryComposer`, `DesignComposer`, etc.) can accept decoupled contributions, execute
 * post-run hooks, and emit structured `BridgeHandoffReceipt` payloads consumable by sibling
 * BridgeTools and Tier 4 `WorkflowOrchestrator` pipelines.
 *
 * @note Thread-safety: `BridgeHandoffReceipt` and `BridgeContractRegistry` must be used on
 *       the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>
#include <functional>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Structured output receipt emitted when a BridgeTool or WorkflowTool finishes execution.
 */
class IDEAM_FOUNDATION_API BridgeHandoffReceipt : public godot::RefCounted {
    GDCLASS(BridgeHandoffReceipt, godot::RefCounted)

private:
    godot::StringName source_bridge_id_;
    godot::Dictionary assets_by_workspace_; ///< workspace_id (String) -> PackedStringArray of res:// paths
    godot::PackedStringArray warnings_;
    godot::PackedStringArray semantic_tags_;
    godot::Dictionary metadata_;

protected:
    static void _bind_methods();

public:
    BridgeHandoffReceipt() = default;
    ~BridgeHandoffReceipt() override = default;

    /** @brief Sets the identifier of the BridgeTool or WorkflowTool that produced this receipt. */
    void set_source_bridge_id(const godot::StringName &p_id) { source_bridge_id_ = p_id; }
    /** @brief Returns the producing bridge/workflow identifier. */
    [[nodiscard]] godot::StringName get_source_bridge_id() const { return source_bridge_id_; }

    /** @brief Replaces the workspace-to-asset-paths map. */
    void set_assets_by_workspace(const godot::Dictionary &p_map) { assets_by_workspace_ = p_map; }
    /** @brief Returns the `workspace_id -> PackedStringArray` map of emitted assets. */
    [[nodiscard]] godot::Dictionary get_assets_by_workspace() const { return assets_by_workspace_; }
    /** @brief Appends a unique `p_asset_path` entry under `p_workspace_id`. */
    void add_workspace_asset(const godot::String &p_workspace_id, const godot::String &p_asset_path);

    /** @brief Replaces the list of non-fatal warnings collected during execution. */
    void set_warnings(const godot::PackedStringArray &p_warnings) { warnings_ = p_warnings; }
    /** @brief Returns collected execution warnings. */
    [[nodiscard]] godot::PackedStringArray get_warnings() const { return warnings_; }
    /** @brief Appends a non-empty warning message. */
    void add_warning(const godot::String &p_warning);

    /** @brief Sets semantic tags characterizing the generated outputs. */
    void set_semantic_tags(const godot::PackedStringArray &p_tags) { semantic_tags_ = p_tags; }
    /** @brief Returns semantic tags characterizing the generated outputs. */
    [[nodiscard]] godot::PackedStringArray get_semantic_tags() const { return semantic_tags_; }

    /** @brief Sets arbitrary supplemental receipt metadata. */
    void set_metadata(const godot::Dictionary &p_metadata) { metadata_ = p_metadata; }
    /** @brief Returns supplemental receipt metadata. */
    [[nodiscard]] godot::Dictionary get_metadata() const { return metadata_; }

    /** @brief Serializes all receipt fields into a JSON-compatible `Dictionary`. */
    [[nodiscard]] godot::Dictionary to_dictionary() const;
};

/**
 * @brief Decoupled contribution descriptor submitted by a domain plugin to a Tier 2 BridgeTool.
 */
struct BridgeContribution {
    godot::StringName bridge_id;    ///< Target BridgeTool ID (e.g. `"ProjectWorkspace"`, `"GeometryComposer"`).
    godot::StringName plugin_id;    ///< Contributing plugin/pack ID (e.g. `"ideam_runtime_sim"`).
    godot::String display_tab;      ///< Optional UI grouping tab label.
    int32_t sort_order = 100;       ///< Ascending sort key within `bridge_id`.
    godot::PackedStringArray semantic_tags; ///< Semantic tags describing this contribution.

    /** @brief Lazily constructs a typed payload `Resource` (manifest, ruleset, preset pack). */
    std::function<godot::Ref<godot::Resource>()> build_payload;
};

/**
 * @brief Post-execution callback invoked after a Tier 2 BridgeTool emits a `BridgeHandoffReceipt`.
 */
struct BridgePostExecuteHook {
    godot::StringName bridge_id; ///< Target BridgeTool ID.
    godot::StringName plugin_id; ///< Owning plugin/pack ID for cleanup.
    godot::String hook_name;     ///< Unique hook name per `(bridge_id, plugin_id)`.
    int32_t priority = 100;      ///< Ascending execution order (lower runs first).

    /** @brief Callback receiving the emitted `BridgeHandoffReceipt`. */
    std::function<void(const godot::Ref<BridgeHandoffReceipt> &p_receipt)> on_executed;
};

/**
 * @brief Cross-DLL singleton registry managing Tier 2 bridge contributions and post-execute hooks.
 */
class IDEAM_FOUNDATION_API BridgeContractRegistry {
private:
    std::vector<BridgeContribution> contributions_;
    std::vector<BridgePostExecuteHook> post_execute_hooks_;

    BridgeContractRegistry() = default;

public:
    /** @brief Returns the process-wide `BridgeContractRegistry` singleton owned by `ideam_foundation`. */
    static BridgeContractRegistry &get_singleton();

    /** @brief Registers or replaces a `BridgeContribution` keyed by `(bridge_id, plugin_id)`, sorted by `sort_order`. */
    void register_contribution(BridgeContribution p_contribution);
    /** @brief Registers or replaces a `BridgePostExecuteHook` keyed by `(bridge_id, plugin_id, hook_name)`, sorted by `priority`. */
    void register_post_execute_hook(BridgePostExecuteHook p_hook);
    /** @brief Removes all contributions and hooks owned by `p_plugin_id`. */
    void unregister_plugin(const godot::StringName &p_plugin_id);
    /** @brief Clears all registered contributions and hooks during module teardown. */
    void clear();

    /** @brief Returns all `BridgeContribution` entries targeting `p_bridge_id` in `sort_order`. */
    [[nodiscard]] std::vector<BridgeContribution> get_contributions_for_bridge(
            const godot::StringName &p_bridge_id) const;

    /** @brief Invokes all `BridgePostExecuteHook` callbacks registered for `p_bridge_id` in priority order. */
    void invoke_post_execute_hooks(
            const godot::StringName &p_bridge_id,
            const godot::Ref<BridgeHandoffReceipt> &p_receipt) const;
};

} // namespace ideam::godot_ext
