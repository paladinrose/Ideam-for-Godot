#include "godot/characters/characters_registration.h"

#include "core/characters/loomis_ideal_male_builder.h"
#include "godot/characters/body_plan_resource.h"
#include "godot/characters/character_apparel_resource.h"
#include "godot/characters/character_feature_gizmo.h"
#include "godot/characters/character_gallery_bank_resource.h"
#include "godot/characters/character_scaffold_gizmo.h"
#include "godot/characters/character_stage_smart_tools.h"
#include "godot/characters/character_topology_gizmo.h"
#include "godot/characters/character_workflow_orchestrator.h"
#include "godot/characters/characters_task_host.h"
#include "godot/characters/characters_task_registration.h"
#include "godot/characters/data_oriented_characters.h"
#include "godot/characters/loomis_character_3d_resource.h"
#include "godot/characters/loomis_character_node_3d.h"
#include "godot/characters/ui/body_plan_authoring_control.h"
#include "godot/characters/ui/character_generator_control.h"
#include "godot/characters/ui/character_modeler.h"
#include "godot/characters/ui/character_morph_slider_panel.h"
#include "godot/characters/ui/constraint_rules_editor.h"
#include "godot/characters/ui/proportion_ruler_editor.h"
#include "godot/characters/ui/scaffold_tree_editor.h"
#include "godot/characters/ui/socket_joint_editor.h"

#ifdef TOOLS_ENABLED
#include "godot/characters/editor/characters_inspector.h"
#include "godot/characters/ideam_characters_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_characters_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        // --- Core Character Resources (4) ---
        GDREGISTER_CLASS(BodyPlanResource);
        GDREGISTER_CLASS(LoomisCharacter3DResource);
        GDREGISTER_CLASS(CharacterApparelResource);
        GDREGISTER_CLASS(CharacterGalleryBankResource);

        // --- Scene Node & Viewport Gizmos (4) ---
        GDREGISTER_CLASS(LoomisCharacterNode3D);
        GDREGISTER_CLASS(CharacterScaffoldGizmo);
        GDREGISTER_CLASS(CharacterTopologyGizmo);
        GDREGISTER_CLASS(CharacterFeatureGizmo);

        // --- DOD Resource & Task Host (2) ---
        GDREGISTER_CLASS(DataOrientedCharacters);
        GDREGISTER_CLASS(CharactersTaskHost);

        // --- Domain Tool UI Panels (7; sub-editors before container) ---
        GDREGISTER_CLASS(ProportionRulerEditor);
        GDREGISTER_CLASS(ScaffoldTreeEditor);
        GDREGISTER_CLASS(SocketJointEditor);
        GDREGISTER_CLASS(ConstraintRulesEditor);
        GDREGISTER_CLASS(BodyPlanAuthoringControl);
        GDREGISTER_CLASS(CharacterMorphSliderPanel);
        GDREGISTER_CLASS(CharacterGeneratorControl);

        // --- Stage SmartTools, Workflow Orchestrator & Modeler Studio (5) ---
        GDREGISTER_CLASS(CharacterScaffoldSmartTool);
        GDREGISTER_CLASS(CharacterTopologySmartTool);
        GDREGISTER_CLASS(CharacterFeatureSmartTool);
        GDREGISTER_CLASS(CharacterWorkflowOrchestrator);
        GDREGISTER_CLASS(CharacterModeler);

        // --- Metamorphic Presets & DOD Task Domain ---
        ideam::core::register_character_metamorphic_presets();
        register_characters_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(CharactersInspector);
        GDREGISTER_CLASS(IdeamCharactersPlugin);
    }
#endif
}

void unregister_characters_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_characters_task_domain();
        ideam::core::unregister_character_metamorphic_presets();
    }
}

} // namespace ideam::godot_ext
