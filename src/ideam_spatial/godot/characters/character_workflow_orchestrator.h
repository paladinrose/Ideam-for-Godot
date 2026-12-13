#pragma once

/**
 * @file character_workflow_orchestrator.h
 * @brief Tier 3/4 `WorkflowOrchestrator` (`CharacterWorkflowOrchestrator`) composing Tier 2/3 stage
 *        `SmartToolBase` components (`CharacterScaffoldSmartTool`, `CharacterTopologySmartTool`,
 *        `CharacterFeatureSmartTool`) across `splines`, `surfaces`, `geometry`, `design`, and
 *        `characters`, executing `Scaffolds -> Topologies -> Features` as a Kahn-wave `TaskGraphDOD`
 *        pipeline (`src/ideam_spatial/godot/characters/`).
 */

#include "export.h"
#include "core/tasks/task_graph_dod.h"
#include "godot/characters/body_plan_resource.h"
#include "godot/characters/character_apparel_resource.h"
#include "godot/characters/character_gallery_bank_resource.h"
#include "godot/characters/character_stage_smart_tools.h"
#include "godot/characters/data_oriented_characters.h"
#include "godot/characters/loomis_character_3d_resource.h"
#include "godot/memory/memory_manager_resource.h"
#include "godot/tools/bridge/bridge_contract.h"
#include "godot/tools/tool_context.h"
#include "godot/tools/workflow/semantic_coverage_report.h"
#include "godot/tools/workflow/workflow_orchestrator.h"
#include "godot/tools/workflow/workflow_profile.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

#include <memory>

namespace ideam::godot_ext {

/**
 * @brief Tier 3 WorkflowOrchestrator executing the `Scaffolds -> Topologies -> Features` character pipeline on `TaskGraphDOD`.
 */
class IDEAM_SPATIAL_API CharacterWorkflowOrchestrator : public WorkflowOrchestrator {
    GDCLASS(CharacterWorkflowOrchestrator, WorkflowOrchestrator)

public:
    struct StageExecutionBridge {
        CharacterScaffoldSmartTool *scaffold_tool = nullptr;
        CharacterTopologySmartTool *topology_tool = nullptr;
        CharacterFeatureSmartTool *feature_tool   = nullptr;
        godot::Ref<BodyPlanResource> body_plan;
        godot::Ref<LoomisCharacter3DResource> character_resource;
        godot::Ref<CharacterApparelResource> apparel_resource;
        godot::Ref<CharacterGalleryBankResource> gallery_bank;
        godot::Ref<DataOrientedCharacters> data_oriented_characters;
        godot::Ref<ToolContext> tool_context;
        godot::Dictionary scaffolds_result;
        godot::Dictionary topologies_result;
        godot::Dictionary features_result;
        godot::Ref<godot::ArrayMesh> built_body_mesh;
        godot::Ref<godot::ArrayMesh> built_apparel_mesh;
        godot::Dictionary built_part_meshes;
    };

private:
    godot::Ref<BodyPlanResource> body_plan_;
    godot::Ref<LoomisCharacter3DResource> character_resource_;
    godot::Ref<CharacterApparelResource> apparel_resource_;
    godot::Ref<CharacterGalleryBankResource> gallery_bank_;
    godot::Ref<MemoryManagerResource> memory_manager_resource_;
    godot::Ref<DataOrientedCharacters> data_oriented_characters_;

    godot::Ref<CharacterScaffoldSmartTool> scaffold_tool_;
    godot::Ref<CharacterTopologySmartTool> topology_tool_;
    godot::Ref<CharacterFeatureSmartTool> feature_tool_;

    std::unique_ptr<StageExecutionBridge> execution_bridge_;
    std::unique_ptr<core::TaskGraphDOD> pipeline_graph_;
    core::MemoryManagerDOD *bound_dod_manager_ = nullptr;
    core::NodeID scaffolds_node_id_            = core::INVALID_ID;
    core::NodeID topologies_node_id_           = core::INVALID_ID;
    core::NodeID features_node_id_             = core::INVALID_ID;

    godot::Ref<godot::ArrayMesh> built_body_mesh_;
    godot::Ref<godot::ArrayMesh> built_apparel_mesh_;
    godot::Dictionary built_part_meshes_;
    godot::Dictionary last_stage_telemetry_;
    int last_pipeline_wave_count_  = 0;
    double last_pipeline_tick_ms_  = 0.0;

    void _ensure_stage_components();

protected:
    static void _bind_methods();

    godot::Ref<BridgeHandoffReceipt> _execute_workflow_impl(
        const godot::Ref<ToolContext> &p_context,
        const godot::Dictionary &p_inputs
    ) override;

public:
    static constexpr const char *WORKFLOW_ID = "CharacterModelerWorkflow";

    CharacterWorkflowOrchestrator();
    ~CharacterWorkflowOrchestrator() override;

    void set_body_plan(const godot::Ref<BodyPlanResource> &p_plan) { body_plan_ = p_plan; }
    [[nodiscard]] godot::Ref<BodyPlanResource> get_body_plan() const { return body_plan_; }

    void set_character_resource(const godot::Ref<LoomisCharacter3DResource> &p_character) { character_resource_ = p_character; }
    [[nodiscard]] godot::Ref<LoomisCharacter3DResource> get_character_resource() const { return character_resource_; }

    void set_apparel_resource(const godot::Ref<CharacterApparelResource> &p_apparel) { apparel_resource_ = p_apparel; }
    [[nodiscard]] godot::Ref<CharacterApparelResource> get_apparel_resource() const { return apparel_resource_; }

    void set_gallery_bank(const godot::Ref<CharacterGalleryBankResource> &p_bank) { gallery_bank_ = p_bank; }
    [[nodiscard]] godot::Ref<CharacterGalleryBankResource> get_gallery_bank() const { return gallery_bank_; }

    void set_memory_manager_resource(const godot::Ref<MemoryManagerResource> &p_mem);
    [[nodiscard]] godot::Ref<MemoryManagerResource> get_memory_manager_resource() const { return memory_manager_resource_; }

    void set_data_oriented_characters(const godot::Ref<DataOrientedCharacters> &p_dod) { data_oriented_characters_ = p_dod; }
    [[nodiscard]] godot::Ref<DataOrientedCharacters> get_data_oriented_characters() const { return data_oriented_characters_; }

    void set_scaffold_tool(const godot::Ref<CharacterScaffoldSmartTool> &p_tool) { scaffold_tool_ = p_tool; }
    [[nodiscard]] godot::Ref<CharacterScaffoldSmartTool> get_scaffold_tool() const { return scaffold_tool_; }

    void set_topology_tool(const godot::Ref<CharacterTopologySmartTool> &p_tool) { topology_tool_ = p_tool; }
    [[nodiscard]] godot::Ref<CharacterTopologySmartTool> get_topology_tool() const { return topology_tool_; }

    void set_feature_tool(const godot::Ref<CharacterFeatureSmartTool> &p_tool) { feature_tool_ = p_tool; }
    [[nodiscard]] godot::Ref<CharacterFeatureSmartTool> get_feature_tool() const { return feature_tool_; }

    /** @brief Creates a `WorkflowProfile` bundling default overrides and bridge wiring for all 3 stages. */
    [[nodiscard]] static godot::Ref<WorkflowProfile> create_default_workflow_profile();

    /**
     * @brief Builds or refreshes the 3-node Kahn-wave `TaskGraphDOD` pipeline (`Scaffolds -> Topologies -> Features`).
     * @return `true` when backed by a valid `MemoryManagerDOD`.
     */
    bool build_pipeline_task_graph();

    /**
     * @brief Convenience wrapper invoking `execute_workflow(p_context, p_inputs)`.
     */
    godot::Ref<BridgeHandoffReceipt> execute_character_pipeline(
        const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>(),
        const godot::Dictionary &p_inputs = godot::Dictionary()
    );

    [[nodiscard]] godot::Dictionary get_last_stage_telemetry() const { return last_stage_telemetry_; }
    [[nodiscard]] int get_last_pipeline_wave_count() const noexcept { return last_pipeline_wave_count_; }
    [[nodiscard]] double get_last_pipeline_tick_ms() const noexcept { return last_pipeline_tick_ms_; }

    [[nodiscard]] godot::Ref<godot::ArrayMesh> get_built_body_mesh() const { return built_body_mesh_; }
    [[nodiscard]] godot::Ref<godot::ArrayMesh> get_built_apparel_mesh() const { return built_apparel_mesh_; }
    [[nodiscard]] godot::Dictionary get_built_part_meshes() const { return built_part_meshes_; }

    godot::Ref<SemanticCoverageReport> evaluate_semantic_coverage(
        const godot::Ref<godot::Resource> &p_rubric,
        const godot::PackedStringArray &p_local_resource_paths = godot::PackedStringArray()
    ) const override;
};

} // namespace ideam::godot_ext
