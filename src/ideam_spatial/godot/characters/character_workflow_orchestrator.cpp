#include "godot/characters/character_workflow_orchestrator.h"

#include "core/tasks/i_native_task.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

namespace {

/**
 * @brief Internal `INativeTask` adapter dispatching a stage `SmartToolBase` node inside `TaskGraphDOD`.
 */
class CharacterStageNativeTask final : public core::INativeTask {
private:
    CharacterWorkflowOrchestrator::StageExecutionBridge *bridge_ = nullptr;
    int stage_index_ = 0; // 0 = Scaffolds, 1 = Topologies, 2 = Features

public:
    CharacterStageNativeTask(CharacterWorkflowOrchestrator::StageExecutionBridge *p_bridge, int p_stage_index)
        : bridge_(p_bridge), stage_index_(p_stage_index) {}

    void prepare(const core::TaskContextPOD &p_context) override {
        (void)p_context;
    }

    void cull_selections(const core::TaskContextPOD &p_context, uint8_t p_dirty_mask) override {
        (void)p_context;
        (void)p_dirty_mask;
    }

    void execute(const core::TaskContextPOD &p_context) override {
        (void)p_context;
        if (!bridge_) {
            return;
        }
        if (stage_index_ == 0 && bridge_->scaffold_tool) {
            bridge_->scaffolds_result = bridge_->scaffold_tool->execute_stage(
                bridge_->body_plan,
                bridge_->gallery_bank,
                bridge_->tool_context
            );
        } else if (stage_index_ == 1 && bridge_->topology_tool) {
            bridge_->topologies_result = bridge_->topology_tool->execute_stage(
                bridge_->character_resource,
                bridge_->data_oriented_characters,
                bridge_->gallery_bank,
                bridge_->tool_context
            );
            const godot::Variant body_v = bridge_->topologies_result.get("body_mesh", godot::Variant());
            if (body_v.get_type() == godot::Variant::OBJECT) {
                bridge_->built_body_mesh = godot::Ref<godot::ArrayMesh>(body_v);
            }
            const godot::Variant parts_v = bridge_->topologies_result.get("part_meshes", godot::Variant());
            if (parts_v.get_type() == godot::Variant::DICTIONARY) {
                bridge_->built_part_meshes = parts_v;
            }
        } else if (stage_index_ == 2 && bridge_->feature_tool) {
            bridge_->features_result = bridge_->feature_tool->execute_stage(
                bridge_->character_resource,
                bridge_->apparel_resource,
                bridge_->data_oriented_characters,
                bridge_->gallery_bank,
                bridge_->tool_context
            );
            const godot::Variant app_v = bridge_->features_result.get("apparel_mesh", godot::Variant());
            if (app_v.get_type() == godot::Variant::OBJECT) {
                bridge_->built_apparel_mesh = godot::Ref<godot::ArrayMesh>(app_v);
            }
        }
    }
};

void append_unique_tag(godot::PackedStringArray &r_tags, const godot::String &p_tag) {
    if (p_tag.is_empty()) return;
    for (int64_t i = 0; i < r_tags.size(); ++i) {
        if (r_tags[i] == p_tag) return;
    }
    r_tags.append(p_tag);
}

void collect_tags_from_array(godot::PackedStringArray &r_dest, const godot::PackedStringArray &p_src) {
    for (int64_t i = 0; i < p_src.size(); ++i) {
        append_unique_tag(r_dest, p_src[i]);
    }
}

godot::Dictionary strip_mesh_objects_for_telemetry(const godot::Dictionary &p_src) {
    godot::Dictionary clean = p_src.duplicate(false);
    clean.erase("body_mesh");
    clean.erase("part_meshes");
    clean.erase("apparel_mesh");
    return clean;
}

} // namespace

void CharacterWorkflowOrchestrator::_bind_methods() {
    using namespace godot;

    ADD_SIGNAL(MethodInfo(
        "stage_completed",
        PropertyInfo(Variant::STRING, "stage_name"),
        PropertyInfo(Variant::DICTIONARY, "telemetry")
    ));

    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("create_default_workflow_profile"),
        &CharacterWorkflowOrchestrator::create_default_workflow_profile
    );

    ClassDB::bind_method(D_METHOD("set_body_plan", "body_plan"), &CharacterWorkflowOrchestrator::set_body_plan);
    ClassDB::bind_method(D_METHOD("get_body_plan"), &CharacterWorkflowOrchestrator::get_body_plan);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "body_plan", PROPERTY_HINT_RESOURCE_TYPE, "BodyPlanResource"),
        "set_body_plan",
        "get_body_plan"
    );

    ClassDB::bind_method(D_METHOD("set_character_resource", "character_resource"), &CharacterWorkflowOrchestrator::set_character_resource);
    ClassDB::bind_method(D_METHOD("get_character_resource"), &CharacterWorkflowOrchestrator::get_character_resource);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "character_resource", PROPERTY_HINT_RESOURCE_TYPE, "LoomisCharacter3DResource"),
        "set_character_resource",
        "get_character_resource"
    );

    ClassDB::bind_method(D_METHOD("set_apparel_resource", "apparel_resource"), &CharacterWorkflowOrchestrator::set_apparel_resource);
    ClassDB::bind_method(D_METHOD("get_apparel_resource"), &CharacterWorkflowOrchestrator::get_apparel_resource);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "apparel_resource", PROPERTY_HINT_RESOURCE_TYPE, "CharacterApparelResource"),
        "set_apparel_resource",
        "get_apparel_resource"
    );

    ClassDB::bind_method(D_METHOD("set_gallery_bank", "gallery_bank"), &CharacterWorkflowOrchestrator::set_gallery_bank);
    ClassDB::bind_method(D_METHOD("get_gallery_bank"), &CharacterWorkflowOrchestrator::get_gallery_bank);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "gallery_bank", PROPERTY_HINT_RESOURCE_TYPE, "CharacterGalleryBankResource"),
        "set_gallery_bank",
        "get_gallery_bank"
    );

    ClassDB::bind_method(D_METHOD("set_memory_manager_resource", "memory_manager"), &CharacterWorkflowOrchestrator::set_memory_manager_resource);
    ClassDB::bind_method(D_METHOD("get_memory_manager_resource"), &CharacterWorkflowOrchestrator::get_memory_manager_resource);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "memory_manager_resource", PROPERTY_HINT_RESOURCE_TYPE, "MemoryManagerResource"),
        "set_memory_manager_resource",
        "get_memory_manager_resource"
    );

    ClassDB::bind_method(D_METHOD("set_data_oriented_characters", "dod_characters"), &CharacterWorkflowOrchestrator::set_data_oriented_characters);
    ClassDB::bind_method(D_METHOD("get_data_oriented_characters"), &CharacterWorkflowOrchestrator::get_data_oriented_characters);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "data_oriented_characters", PROPERTY_HINT_RESOURCE_TYPE, "DataOrientedCharacters"),
        "set_data_oriented_characters",
        "get_data_oriented_characters"
    );

    ClassDB::bind_method(D_METHOD("set_scaffold_tool", "tool"), &CharacterWorkflowOrchestrator::set_scaffold_tool);
    ClassDB::bind_method(D_METHOD("get_scaffold_tool"), &CharacterWorkflowOrchestrator::get_scaffold_tool);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "scaffold_tool", PROPERTY_HINT_NONE, "CharacterScaffoldSmartTool"),
        "set_scaffold_tool",
        "get_scaffold_tool"
    );

    ClassDB::bind_method(D_METHOD("set_topology_tool", "tool"), &CharacterWorkflowOrchestrator::set_topology_tool);
    ClassDB::bind_method(D_METHOD("get_topology_tool"), &CharacterWorkflowOrchestrator::get_topology_tool);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "topology_tool", PROPERTY_HINT_NONE, "CharacterTopologySmartTool"),
        "set_topology_tool",
        "get_topology_tool"
    );

    ClassDB::bind_method(D_METHOD("set_feature_tool", "tool"), &CharacterWorkflowOrchestrator::set_feature_tool);
    ClassDB::bind_method(D_METHOD("get_feature_tool"), &CharacterWorkflowOrchestrator::get_feature_tool);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "feature_tool", PROPERTY_HINT_NONE, "CharacterFeatureSmartTool"),
        "set_feature_tool",
        "get_feature_tool"
    );

    ClassDB::bind_method(D_METHOD("build_pipeline_task_graph"), &CharacterWorkflowOrchestrator::build_pipeline_task_graph);
    ClassDB::bind_method(
        D_METHOD("execute_character_pipeline", "context", "inputs"),
        &CharacterWorkflowOrchestrator::execute_character_pipeline,
        DEFVAL(Ref<ToolContext>()),
        DEFVAL(Dictionary())
    );
    ClassDB::bind_method(D_METHOD("get_last_stage_telemetry"), &CharacterWorkflowOrchestrator::get_last_stage_telemetry);
    ClassDB::bind_method(D_METHOD("get_last_pipeline_wave_count"), &CharacterWorkflowOrchestrator::get_last_pipeline_wave_count);
    ClassDB::bind_method(D_METHOD("get_last_pipeline_tick_ms"), &CharacterWorkflowOrchestrator::get_last_pipeline_tick_ms);
    ClassDB::bind_method(D_METHOD("get_built_body_mesh"), &CharacterWorkflowOrchestrator::get_built_body_mesh);
    ClassDB::bind_method(D_METHOD("get_built_apparel_mesh"), &CharacterWorkflowOrchestrator::get_built_apparel_mesh);
    ClassDB::bind_method(D_METHOD("get_built_part_meshes"), &CharacterWorkflowOrchestrator::get_built_part_meshes);
}

CharacterWorkflowOrchestrator::CharacterWorkflowOrchestrator() {
    set_workflow_id(godot::StringName(WORKFLOW_ID));
}

CharacterWorkflowOrchestrator::~CharacterWorkflowOrchestrator() {
    pipeline_graph_.reset();
    execution_bridge_.reset();
    bound_dod_manager_ = nullptr;
}

void CharacterWorkflowOrchestrator::set_memory_manager_resource(const godot::Ref<MemoryManagerResource> &p_mem) {
    if (memory_manager_resource_ != p_mem) {
        pipeline_graph_.reset();
        bound_dod_manager_ = nullptr;
        memory_manager_resource_ = p_mem;
        if (data_oriented_characters_.is_valid()) {
            data_oriented_characters_->set_memory_manager_resource(memory_manager_resource_);
        }
    }
}

void CharacterWorkflowOrchestrator::_ensure_stage_components() {
    if (scaffold_tool_.is_null()) {
        scaffold_tool_.instantiate();
    }
    if (topology_tool_.is_null()) {
        topology_tool_.instantiate();
    }
    if (feature_tool_.is_null()) {
        feature_tool_.instantiate();
    }
    if (memory_manager_resource_.is_null()) {
        memory_manager_resource_.instantiate();
        memory_manager_resource_->initialize_backend();
    }
    if (data_oriented_characters_.is_null()) {
        data_oriented_characters_.instantiate();
    }
    if (data_oriented_characters_->get_memory_manager_resource() != memory_manager_resource_) {
        data_oriented_characters_->set_memory_manager_resource(memory_manager_resource_);
    }
    if (!execution_bridge_) {
        execution_bridge_ = std::make_unique<StageExecutionBridge>();
    }
}

godot::Ref<WorkflowProfile> CharacterWorkflowOrchestrator::create_default_workflow_profile() {
    godot::Ref<WorkflowProfile> wf;
    wf.instantiate();
    wf->set_workflow_id(godot::StringName(WORKFLOW_ID));
    wf->set_profile_name("Default Character Modeler Pipeline");
    wf->set_help_topic_id(godot::StringName("CharacterWorkflowOrchestrator"));

    wf->set_smart_tool_override(
        godot::StringName(CharacterScaffoldSmartTool::TOOL_ID),
        CharacterScaffoldSmartTool::create_default_profile()
    );
    wf->set_smart_tool_override(
        godot::StringName(CharacterTopologySmartTool::TOOL_ID),
        CharacterTopologySmartTool::create_default_profile()
    );
    wf->set_smart_tool_override(
        godot::StringName(CharacterFeatureSmartTool::TOOL_ID),
        CharacterFeatureSmartTool::create_default_profile()
    );

    godot::Dictionary wiring;
    godot::Dictionary edge1;
    edge1["from"] = godot::String("Scaffolds");
    edge1["to"]   = godot::String("Topologies");
    godot::Dictionary edge2;
    edge2["from"] = godot::String("Topologies");
    edge2["to"]   = godot::String("Features");
    godot::Array edges;
    edges.append(edge1);
    edges.append(edge2);
    wiring["pipeline_edges"] = edges;
    wiring["pipeline_order"] = godot::String("Scaffolds -> Topologies -> Features");
    wf->set_bridge_wiring(wiring);

    godot::PackedStringArray tags;
    tags.append("characters");
    tags.append("workflow");
    tags.append("scaffolds");
    tags.append("topologies");
    tags.append("features");
    tags.append("loomis");
    wf->set_semantic_tags(tags);
    return wf;
}

bool CharacterWorkflowOrchestrator::build_pipeline_task_graph() {
    _ensure_stage_components();
    core::MemoryManagerDOD *mgr = memory_manager_resource_.is_valid()
        ? memory_manager_resource_->get_dod_manager()
        : nullptr;
    if (!mgr) {
        return false;
    }

    pipeline_graph_ = std::make_unique<core::TaskGraphDOD>(mgr);
    bound_dod_manager_ = mgr;
    pipeline_graph_->configure_command_arenas(4096, 256 * sizeof(int64_t));
    // Stage SmartTools mutate Godot Resources; execute sequentially in deterministic Kahn wave order on main thread.
    pipeline_graph_->set_parallel_execution_enabled(false);

    scaffolds_node_id_  = pipeline_graph_->add_task_node(core::TaskTypeDOD::NATIVE_CPU);
    topologies_node_id_ = pipeline_graph_->add_task_node(core::TaskTypeDOD::NATIVE_CPU);
    features_node_id_   = pipeline_graph_->add_task_node(core::TaskTypeDOD::NATIVE_CPU);

    pipeline_graph_->configure_native_interface(
        scaffolds_node_id_,
        std::make_unique<CharacterStageNativeTask>(execution_bridge_.get(), 0)
    );
    pipeline_graph_->configure_native_interface(
        topologies_node_id_,
        std::make_unique<CharacterStageNativeTask>(execution_bridge_.get(), 1)
    );
    pipeline_graph_->configure_native_interface(
        features_node_id_,
        std::make_unique<CharacterStageNativeTask>(execution_bridge_.get(), 2)
    );

    pipeline_graph_->connect_nodes(scaffolds_node_id_, 0u, topologies_node_id_, 0u);
    pipeline_graph_->connect_nodes(topologies_node_id_, 0u, features_node_id_, 0u);
    return true;
}

godot::Ref<BridgeHandoffReceipt> CharacterWorkflowOrchestrator::execute_character_pipeline(
    const godot::Ref<ToolContext> &p_context,
    const godot::Dictionary &p_inputs
) {
    return execute_workflow(p_context, p_inputs);
}

godot::Ref<BridgeHandoffReceipt> CharacterWorkflowOrchestrator::_execute_workflow_impl(
    const godot::Ref<ToolContext> &p_context,
    const godot::Dictionary &p_inputs
) {
    _ensure_stage_components();

    if (p_inputs.has("body_plan")) {
        godot::Ref<BodyPlanResource> bp = p_inputs["body_plan"];
        if (bp.is_valid()) body_plan_ = bp;
    }
    if (p_inputs.has("character_resource")) {
        godot::Ref<LoomisCharacter3DResource> ch = p_inputs["character_resource"];
        if (ch.is_valid()) character_resource_ = ch;
    }
    if (p_inputs.has("apparel_resource")) {
        godot::Ref<CharacterApparelResource> ap = p_inputs["apparel_resource"];
        if (ap.is_valid()) apparel_resource_ = ap;
    }
    if (p_inputs.has("gallery_bank")) {
        godot::Ref<CharacterGalleryBankResource> bank = p_inputs["gallery_bank"];
        if (bank.is_valid()) gallery_bank_ = bank;
    }

    if (character_resource_.is_null()) {
        character_resource_.instantiate();
        if (body_plan_.is_valid()) {
            character_resource_->set_body_plan(body_plan_);
            character_resource_->set_character_name(body_plan_->get_species_name() + godot::String(" Instance"));
        } else {
            character_resource_->ensure_default_body_plan();
        }
    }
    if (body_plan_.is_null()) {
        character_resource_->ensure_default_body_plan();
        body_plan_ = character_resource_->get_body_plan();
    } else if (character_resource_->get_body_plan() != body_plan_) {
        character_resource_->set_body_plan(body_plan_);
    }

    core::MemoryManagerDOD *mgr = memory_manager_resource_->get_dod_manager();
    if (!pipeline_graph_ || bound_dod_manager_ != mgr) {
        build_pipeline_task_graph();
    }

    *execution_bridge_ = StageExecutionBridge{};
    execution_bridge_->scaffold_tool            = scaffold_tool_.ptr();
    execution_bridge_->topology_tool            = topology_tool_.ptr();
    execution_bridge_->feature_tool             = feature_tool_.ptr();
    execution_bridge_->body_plan                = body_plan_;
    execution_bridge_->character_resource       = character_resource_;
    execution_bridge_->apparel_resource         = apparel_resource_;
    execution_bridge_->gallery_bank             = gallery_bank_;
    execution_bridge_->data_oriented_characters = data_oriented_characters_;
    execution_bridge_->tool_context             = p_context;

    if (pipeline_graph_) {
        pipeline_graph_->execute_graph_dod(0.0);
        const core::GraphTickTelemetryPOD &tick = pipeline_graph_->get_last_tick_telemetry();
        last_pipeline_wave_count_ = static_cast<int>(tick.wave_count);
        last_pipeline_tick_ms_    = tick.total_tick_ms;
    } else {
        last_pipeline_wave_count_ = 0;
        last_pipeline_tick_ms_    = 0.0;
    }

    built_body_mesh_    = execution_bridge_->built_body_mesh;
    built_apparel_mesh_ = execution_bridge_->built_apparel_mesh;
    built_part_meshes_  = execution_bridge_->built_part_meshes;

    const godot::Dictionary sc_clean = strip_mesh_objects_for_telemetry(execution_bridge_->scaffolds_result);
    const godot::Dictionary tp_clean = strip_mesh_objects_for_telemetry(execution_bridge_->topologies_result);
    const godot::Dictionary ft_clean = strip_mesh_objects_for_telemetry(execution_bridge_->features_result);

    last_stage_telemetry_.clear();
    last_stage_telemetry_["Scaffolds"]               = sc_clean;
    last_stage_telemetry_["Topologies"]              = tp_clean;
    last_stage_telemetry_["Features"]                = ft_clean;
    last_stage_telemetry_["task_graph_wave_count"]   = last_pipeline_wave_count_;
    last_stage_telemetry_["task_graph_tick_ms"]      = last_pipeline_tick_ms_;

    emit_signal("stage_completed", godot::String("Scaffolds"), sc_clean);
    emit_signal("stage_completed", godot::String("Topologies"), tp_clean);
    emit_signal("stage_completed", godot::String("Features"), ft_clean);

    godot::Ref<BridgeHandoffReceipt> receipt;
    receipt.instantiate();
    receipt->set_source_bridge_id(get_workflow_id());

    if (body_plan_.is_valid() && !body_plan_->get_path().is_empty()) {
        receipt->add_workspace_asset("CharacterModeler", body_plan_->get_path());
        receipt->add_workspace_asset("DesignComposer", body_plan_->get_path());
    }
    if (character_resource_.is_valid() && !character_resource_->get_path().is_empty()) {
        receipt->add_workspace_asset("CharacterModeler", character_resource_->get_path());
        receipt->add_workspace_asset("SurfacesComposer", character_resource_->get_path());
    }
    if (apparel_resource_.is_valid() && !apparel_resource_->get_path().is_empty()) {
        receipt->add_workspace_asset("CharacterModeler", apparel_resource_->get_path());
    }

    if (!bool(sc_clean.get("is_balanced", true))) {
        receipt->add_warning("Loomis center-of-gravity plumb line lies outside ground support disk.");
    }

    godot::PackedStringArray tags;
    append_unique_tag(tags, "character_workflow");
    append_unique_tag(tags, "scaffolds");
    append_unique_tag(tags, "topologies");
    append_unique_tag(tags, "features");
    if (body_plan_.is_valid()) collect_tags_from_array(tags, body_plan_->get_semantic_tags());
    if (character_resource_.is_valid()) collect_tags_from_array(tags, character_resource_->get_semantic_tags());
    receipt->set_semantic_tags(tags);

    godot::PackedStringArray stage_names;
    stage_names.append("Scaffolds");
    stage_names.append("Topologies");
    stage_names.append("Features");

    godot::Dictionary meta;
    meta["pipeline_stages"]       = stage_names;
    meta["task_graph_wave_count"] = last_pipeline_wave_count_;
    meta["task_graph_tick_ms"]    = last_pipeline_tick_ms_;
    meta["scaffolds"]             = sc_clean;
    meta["topologies"]            = tp_clean;
    meta["features"]              = ft_clean;
    meta["part_mesh_count"]       = tp_clean.get("part_mesh_count", 0);
    meta["skeleton_bone_count"]   = ft_clean.get("skeleton_bone_count", 0);
    meta["ragdoll_collider_count"] = ft_clean.get("ragdoll_collider_count", 0);
    receipt->set_metadata(meta);

    return receipt;
}

godot::Ref<SemanticCoverageReport> CharacterWorkflowOrchestrator::evaluate_semantic_coverage(
    const godot::Ref<godot::Resource> &p_rubric,
    const godot::PackedStringArray &p_local_resource_paths
) const {
    godot::Ref<SemanticCoverageReport> report;
    report.instantiate();

    godot::PackedStringArray local_tags;
    append_unique_tag(local_tags, "characters");
    append_unique_tag(local_tags, "loomis");
    append_unique_tag(local_tags, "scaffolds");
    append_unique_tag(local_tags, "topologies");
    append_unique_tag(local_tags, "features");
    if (body_plan_.is_valid()) collect_tags_from_array(local_tags, body_plan_->get_semantic_tags());
    if (character_resource_.is_valid()) collect_tags_from_array(local_tags, character_resource_->get_semantic_tags());
    if (scaffold_tool_.is_valid() && scaffold_tool_->get_default_profile().is_valid()) {
        collect_tags_from_array(local_tags, scaffold_tool_->get_default_profile()->get_semantic_tags());
    }
    if (topology_tool_.is_valid() && topology_tool_->get_default_profile().is_valid()) {
        collect_tags_from_array(local_tags, topology_tool_->get_default_profile()->get_semantic_tags());
    }
    if (feature_tool_.is_valid() && feature_tool_->get_default_profile().is_valid()) {
        collect_tags_from_array(local_tags, feature_tool_->get_default_profile()->get_semantic_tags());
    }

    godot::PackedStringArray matched_paths = p_local_resource_paths;
    if (body_plan_.is_valid() && !body_plan_->get_path().is_empty()) {
        matched_paths.append(body_plan_->get_path());
    }
    if (character_resource_.is_valid() && !character_resource_->get_path().is_empty()) {
        matched_paths.append(character_resource_->get_path());
    }

    if (p_rubric.is_valid()) {
        if (p_rubric->has_method("get_rubric_id")) {
            report->set_rubric_id(godot::StringName(godot::String(p_rubric->call("get_rubric_id"))));
        }
        if (p_rubric->has_method("get_prioritized_tags") && p_rubric->has_method("get_coverage_thresholds")) {
            const godot::Dictionary tags       = p_rubric->call("get_prioritized_tags");
            const godot::Dictionary thresholds = p_rubric->call("get_coverage_thresholds");
            const godot::Array keys            = tags.keys();
            for (int i = 0; i < keys.size(); ++i) {
                const godot::String tag = godot::String(keys[i]);
                const float threshold   = thresholds.has(tag) ? static_cast<float>(thresholds[tag]) : 0.5f;
                bool has_tag            = false;
                for (int64_t t = 0; t < local_tags.size(); ++t) {
                    if (local_tags[t].nocasecmp_to(tag) == 0) {
                        has_tag = true;
                        break;
                    }
                }
                report->record_tag_coverage(
                    tag,
                    has_tag ? 1.0f : 0.0f,
                    threshold,
                    has_tag ? matched_paths : godot::PackedStringArray()
                );
            }
        }
    }

    return report;
}

} // namespace ideam::godot_ext
