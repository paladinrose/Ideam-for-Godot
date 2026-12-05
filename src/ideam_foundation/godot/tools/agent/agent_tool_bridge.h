#pragma once

/**
 * @file agent_tool_bridge.h
 * @brief Tier 5 (`AgentTool`) transport-agnostic SLM/LLM tool-calling bridge.
 *
 * Shared foundation for:
 * - Offline sememe fallback backends (`IdeamLinguistics`).
 * - Built-in local SLM workers (GGUF/IPC with grammar-constrained decoding).
 * - External LLM agents running Rubric -> Coverage Heatmap -> Gap-Fill -> Workflow loops.
 * - Interactive tutorial co-pilots executing reversible property edits.
 *
 * @note Thread-safety: `AgentToolBridge` mutates `ToolContext`, invokes `WorkflowOrchestrator`,
 *       and emits Godot signals; all calls must occur on the Godot main thread.
 */

#include "export.h"
#include "godot/tools/agent/semantic_style_rubric.h"
#include "godot/tools/tool_context.h"
#include "godot/tools/tool_registry.h"
#include "godot/tools/workflow/semantic_coverage_report.h"
#include "godot/tools/workflow/workflow_orchestrator.h"

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Transport backend kind used by a Tier 5 `AgentToolBridge`.
 */
enum AgentBackendKind : int32_t {
    AGENT_BACKEND_OFFLINE_SEMEME = 0, ///< Deterministic offline linguistic/sememe fallback.
    AGENT_BACKEND_LOCAL_SLM_IPC  = 1, ///< Local GGUF/IPC small language model worker.
    AGENT_BACKEND_EXTERNAL_LLM   = 2  ///< External LLM agent integration hook.
};

/**
 * @brief Transport-agnostic Tier 5 bridge exporting tool schemas, evaluating rubrics, and dispatching undoable edits.
 */
class IDEAM_FOUNDATION_API AgentToolBridge : public godot::RefCounted {
    GDCLASS(AgentToolBridge, godot::RefCounted)

private:
    godot::StringName agent_id_    = godot::StringName("DefaultAgentBridge");
    AgentBackendKind backend_kind_ = AGENT_BACKEND_OFFLINE_SEMEME;

protected:
    static void _bind_methods();

public:
    AgentToolBridge() = default;
    ~AgentToolBridge() override = default;

    /** @brief Sets the agent bridge identifier. */
    void set_agent_id(const godot::StringName &p_id) { agent_id_ = p_id; }
    /** @brief Returns the agent bridge identifier. */
    [[nodiscard]] godot::StringName get_agent_id() const { return agent_id_; }

    /** @brief Sets the transport backend kind. */
    void set_backend_kind(AgentBackendKind p_kind) { backend_kind_ = p_kind; }
    /** @brief Returns the active transport backend kind. */
    [[nodiscard]] AgentBackendKind get_backend_kind() const noexcept { return backend_kind_; }

    /** @brief Exports JSON-compatible tool schemas from `ToolRegistry` for SLM/LLM tool calling. */
    [[nodiscard]] godot::Array export_registered_tool_schemas() const;

    /**
     * @brief Evaluates `p_rubric` against `p_workflow`, updates `p_context->set_active_rubric()`,
     *        and emits `coverage_evaluated`.
     * @param p_rubric Prioritized `SemanticStyleRubric`.
     * @param p_workflow Target Tier 4 `WorkflowOrchestrator`.
     * @param p_context Optional session `ToolContext`.
     * @param p_local_resource_paths Optional candidate `res://` asset paths.
     * @return Computed `SemanticCoverageReport` heatmap.
     */
    godot::Ref<SemanticCoverageReport> evaluate_rubric_against_workflow(
            const godot::Ref<SemanticStyleRubric> &p_rubric,
            const godot::Ref<WorkflowOrchestrator> &p_workflow,
            const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>(),
            const godot::PackedStringArray &p_local_resource_paths = godot::PackedStringArray());

    /**
     * @brief Executes a reversible property mutation wrapped in `ToolContext::get_undo_redo()`
     *        and emits `agent_action_dispatched`.
     * @param p_context Optional session `ToolContext` supplying `IdeamUndoRedo`.
     * @param p_action_name Human-readable Undo/Redo action label.
     * @param p_target Target `godot::Object` whose property will be updated.
     * @param p_property Property name on `p_target`.
     * @param p_new_value New property value.
     * @return `true` if `p_target` and `p_property` were valid and mutated.
     */
    bool dispatch_reversible_property_change(
            const godot::Ref<ToolContext> &p_context,
            const godot::String &p_action_name,
            godot::Object *p_target,
            const godot::StringName &p_property,
            const godot::Variant &p_new_value);
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::AgentBackendKind);
