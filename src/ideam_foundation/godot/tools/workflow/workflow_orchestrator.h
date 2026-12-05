#pragma once

/**
 * @file workflow_orchestrator.h
 * @brief Tier 4 (`WorkflowTool`) execution base coordinating BridgeTools and SmartTools.
 *
 * Automatically pushes `WorkflowProfile` overrides into `ToolContext` before execution and
 * pops them on exit so global user preferences for Tier 3 `SmartTool`s remain untouched.
 * Exposes `evaluate_semantic_coverage()` for Tier 5 `AgentTool` rubric heatmaps and emits
 * `BridgeHandoffReceipt` payloads so generated outputs remain editable by lower-tier tools.
 *
 * @note Thread-safety: `WorkflowOrchestrator` is a `godot::RefCounted` object emitting signals;
 *       execution and coverage evaluation must run on the Godot main thread.
 */

#include "export.h"
#include "godot/tools/bridge/bridge_contract.h"
#include "godot/tools/tool_context.h"
#include "godot/tools/workflow/semantic_coverage_report.h"
#include "godot/tools/workflow/workflow_profile.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Base class for Tier 4 multi-plugin workflow orchestrators.
 */
class IDEAM_FOUNDATION_API WorkflowOrchestrator : public godot::RefCounted {
    GDCLASS(WorkflowOrchestrator, godot::RefCounted)

protected:
    godot::StringName workflow_id_;
    godot::Ref<WorkflowProfile> workflow_profile_;
    godot::Ref<BridgeHandoffReceipt> last_receipt_;

    static void _bind_methods();

    /**
     * @brief Subclass hook executing TaskGraphs, ProcGen, and BridgeTools under active profile overrides.
     * @param p_context Active `ToolContext` (always valid inside `execute_workflow()`).
     * @param p_inputs Execution input dictionary.
     * @return Emitted `BridgeHandoffReceipt`.
     */
    virtual godot::Ref<BridgeHandoffReceipt> _execute_workflow_impl(
            const godot::Ref<ToolContext> &p_context,
            const godot::Dictionary &p_inputs);

public:
    WorkflowOrchestrator() = default;
    ~WorkflowOrchestrator() override = default;

    /** @brief Sets the workflow identifier stamped onto emitted receipts and signals. */
    void set_workflow_id(const godot::StringName &p_id) { workflow_id_ = p_id; }
    /** @brief Returns the workflow identifier. */
    [[nodiscard]] godot::StringName get_workflow_id() const { return workflow_id_; }

    /** @brief Sets the `WorkflowProfile` applied during `execute_workflow()`. */
    void set_workflow_profile(const godot::Ref<WorkflowProfile> &p_profile) { workflow_profile_ = p_profile; }
    /** @brief Returns the active `WorkflowProfile` (may be null). */
    [[nodiscard]] godot::Ref<WorkflowProfile> get_workflow_profile() const { return workflow_profile_; }

    /** @brief Returns the `BridgeHandoffReceipt` produced by the most recent `execute_workflow()` call. */
    [[nodiscard]] godot::Ref<BridgeHandoffReceipt> get_last_receipt() const { return last_receipt_; }

    /**
     * @brief Evaluates local resource coverage against a Tier 5 `SemanticStyleRubric`.
     * @param p_rubric Rubric resource exposing `get_rubric_id()`, `get_prioritized_tags()`, and `get_coverage_thresholds()`.
     * @param p_local_resource_paths Optional candidate `res://` asset paths to inspect in subclasses.
     * @return Populated `SemanticCoverageReport` heatmap.
     */
    virtual godot::Ref<SemanticCoverageReport> evaluate_semantic_coverage(
            const godot::Ref<godot::Resource> &p_rubric,
            const godot::PackedStringArray &p_local_resource_paths = godot::PackedStringArray()) const;

    /**
     * @brief Scoped execution wrapper pushing `workflow_profile` overrides, running `_execute_workflow_impl()`,
     *        popping overrides, and emitting `workflow_completed`.
     * @param p_context Optional session `ToolContext` (instantiates a temporary one if null).
     * @param p_inputs Optional workflow parameter dictionary.
     * @return Emitted `BridgeHandoffReceipt`.
     */
    godot::Ref<BridgeHandoffReceipt> execute_workflow(
            const godot::Ref<ToolContext> &p_context,
            const godot::Dictionary &p_inputs = godot::Dictionary());
};

} // namespace ideam::godot_ext
