#pragma once

/**
 * @file character_modeler.h
 * @brief Dual-Mode Tier 2/3 Orchestration Workspace (`CharacterModeler`, `ToolWorkspace`)
 *        for `IdeamCharacters` (`src/ideam_spatial/godot/characters/ui/`), working identically
 *        in Editor (Context 2) and Runtime Avatar Creator (Context 4).
 *
 * Composes:
 *   - `CharacterWorkflowOrchestrator` executing the `Scaffolds -> Topologies -> Features`
 *     `TaskGraphDOD` pipeline across `CharacterScaffoldSmartTool`,
 *     `CharacterTopologySmartTool`, and `CharacterFeatureSmartTool`.
 *   - Top Ribbon (`ribbon_slot_`): 4-tool `IdeamSpatialToolbar` (`Scaffolding`, `Topology`,
 *     `Features`, persistent `Details` toggle) + pipeline telemetry readout.
 *   - Embedded 3D Studio Viewport (`IdeamViewport3DHost`) hosting a live `LoomisCharacterNode3D`
 *     with all 3 trans-environment `IdeamGizmo`s (`CharacterScaffoldGizmo`,
 *     `CharacterTopologyGizmo`, `CharacterFeatureGizmo`) and studio orbit camera.
 *   - Modes (`ModelerMode`): `MODE_PLAN_AUTHORING` & `MODE_CHARACTER_GENERATOR`.
 */

#include "export.h"
#include "godot/characters/body_plan_resource.h"
#include "godot/characters/character_apparel_resource.h"
#include "godot/characters/character_feature_gizmo.h"
#include "godot/characters/character_gallery_bank_resource.h"
#include "godot/characters/character_scaffold_gizmo.h"
#include "godot/characters/character_topology_gizmo.h"
#include "godot/characters/character_workflow_orchestrator.h"
#include "godot/characters/loomis_character_3d_resource.h"
#include "godot/characters/loomis_character_node_3d.h"
#include "godot/gizmos/ideam_spatial_toolbar.h"
#include "godot/gizmos/ideam_viewport_3d_host.h"
#include "godot/tools/bridge/bridge_contract.h"
#include "godot/tools/tool_workspace.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/resource.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Context-aware studio ToolWorkspace hosting Loomis character authoring, live 3D gizmos,
 *        and the `CharacterWorkflowOrchestrator` (`Scaffolds -> Topologies -> Features`) pipeline.
 */
class IDEAM_SPATIAL_API CharacterModeler : public ToolWorkspace {
    GDCLASS(CharacterModeler, ToolWorkspace)

public:
    /**
     * @brief Primary editing workflow modes exposed in the workspace command bar.
     */
    enum ModelerMode : int32_t {
        MODE_PLAN_AUTHORING      = 0, ///< Edit `BodyPlanResource` schemas and browse gallery banks.
        MODE_CHARACTER_GENERATOR = 1  ///< Sculpt character instances with bounded sliders, LODs, and details.
    };

private:
    static uint64_t shared_instance_id_;
    static uint64_t shared_window_id_;

    ModelerMode active_mode_ = MODE_PLAN_AUTHORING;
    godot::Ref<BodyPlanResource> active_body_plan_;
    godot::Ref<LoomisCharacter3DResource> active_character_;
    godot::Ref<CharacterApparelResource> active_apparel_;
    godot::Ref<CharacterGalleryBankResource> active_gallery_bank_;
    godot::Ref<CharacterWorkflowOrchestrator> workflow_orchestrator_;

    godot::Button *btn_mode_authoring_   = nullptr;
    godot::Button *btn_mode_generator_   = nullptr;
    godot::Button *btn_new_plan_         = nullptr;
    godot::Button *btn_new_character_    = nullptr;
    godot::Button *btn_new_bank_         = nullptr;
    godot::Button *btn_run_pipeline_     = nullptr;
    godot::Label *workflow_status_lbl_   = nullptr;

    // Trans-environment 3D studio stage & spatial toolbar
    IdeamSpatialToolbar *spatial_toolbar_   = nullptr;
    IdeamViewport3DHost *viewport_3d_host_  = nullptr;
    uint64_t viewport_3d_host_id_           = 0ULL;
    LoomisCharacterNode3D *preview_node_    = nullptr;
    uint64_t preview_node_id_               = 0ULL;
    godot::Ref<CharacterScaffoldGizmo> gizmo_scaffold_;
    godot::Ref<CharacterTopologyGizmo> gizmo_topology_;
    godot::Ref<CharacterFeatureGizmo> gizmo_feature_;

    void _ensure_workspace_resources();
    void _setup_spatial_studio();
    void _sync_preview_character();
    void _rebuild_active_view();
    [[nodiscard]] IdeamViewport3DHost *_resolve_viewport_host() const;
    [[nodiscard]] LoomisCharacterNode3D *_resolve_preview_node() const;

protected:
    static void _bind_methods();

    void _populate_command_bar(godot::HBoxContainer *p_custom_actions) override;
    godot::Control *_create_domain_control_for_asset(const godot::Ref<godot::Resource> &p_asset) override;
    void _on_active_asset_switched(const godot::Ref<godot::Resource> &p_asset) override;

public:
    static constexpr const char *WORKSPACE_ID = "CharacterModeler";

    CharacterModeler();
    ~CharacterModeler() override;

    void _ready() override;

    void set_modeler_mode(ModelerMode p_mode);
    [[nodiscard]] ModelerMode get_modeler_mode() const noexcept { return active_mode_; }

    void set_active_gallery_bank(const godot::Ref<CharacterGalleryBankResource> &p_bank);
    [[nodiscard]] godot::Ref<CharacterGalleryBankResource> get_active_gallery_bank() const { return active_gallery_bank_; }

    void set_workflow_orchestrator(const godot::Ref<CharacterWorkflowOrchestrator> &p_orchestrator);
    [[nodiscard]] godot::Ref<CharacterWorkflowOrchestrator> get_workflow_orchestrator() const { return workflow_orchestrator_; }

    /**
     * @brief Executes the `Scaffolds -> Topologies -> Features` `TaskGraphDOD` pipeline on active assets.
     */
    godot::Ref<BridgeHandoffReceipt> run_character_workflow();

    [[nodiscard]] IdeamViewport3DHost *get_viewport_3d_host() const;
    [[nodiscard]] LoomisCharacterNode3D *get_preview_node() const;

    void _on_mode_pressed(int p_mode);
    void _on_new_body_plan_pressed();
    void _on_new_character_pressed();
    void _on_new_gallery_bank_pressed();
    void _on_run_pipeline_pressed();
    void _on_spatial_mode_changed(const godot::StringName &p_mode_id);
    void _on_spatial_toggle_changed(const godot::StringName &p_toggle_id, bool p_pressed);
    void _on_preview_lod_changed(int p_lod_level);

    /** @brief Returns an embedded `CharacterModeler` under `p_owner` or focuses/creates the shared floating window. */
    static CharacterModeler *get_or_create_shared_modeler(godot::Control *p_owner = nullptr);

    /** @brief Opens or focuses the shared `CharacterModeler` window and loads `p_resource`. */
    static void open_character_resource(
        const godot::Ref<godot::Resource> &p_resource,
        godot::Control *p_owner = nullptr
    );
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::CharacterModeler::ModelerMode);
