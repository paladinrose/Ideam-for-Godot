#include "godot/design/design_registration.h"

#include "godot/design/bio_containers_3d.h"
#include "godot/design/blueprint_resource.h"
#include "godot/design/container_3d.h"
#include "godot/design/design_style_3d_resource.h"
#include "godot/design/design_task_registration.h"
#include "godot/design/form_scaffold_node_3d.h"
#include "godot/design/form_scaffold_resource.h"
#include "godot/design/metamorphic_container_3d.h"
#include "godot/design/parametric_assembly_resource.h"
#include "godot/design/proportion_ruler_resource.h"
#include "godot/design/socket_3d.h"
#include "godot/design/staged_cluster_node_3d.h"
#include "godot/design/symmetrical_container_3d.h"
#include "godot/project_tools/ideam_project_contribution_registry.h"
#include "godot/project_tools/project_blueprint_resource.h"
#include "godot/design/ui/blueprint_editor_control.h"
#include "godot/design/ui/design_composer.h"
#include "godot/design/ui/form_scaffold_control.h"

#ifdef TOOLS_ENABLED
#include "godot/design/editor/design_inspector.h"
#include "godot/design/ideam_design_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_design_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        // --- Design Style & Scaffold Resources (7) ---
        GDREGISTER_CLASS(DesignStyle3DResource);
        GDREGISTER_CLASS(ProportionRulerGraphResource);
        GDREGISTER_CLASS(FormScaffoldResource);
        GDREGISTER_CLASS(BlueprintResource);
        GDREGISTER_CLASS(BlueprintCanvas2D);
        GDREGISTER_CLASS(ParametricAssemblyRecipeResource);
        GDREGISTER_CLASS(MetamorphicMutationResource);

        // --- Sockets, Scaffolds & Trans-Environment Gizmos (4) ---
        GDREGISTER_CLASS(Socket3D);
        GDREGISTER_CLASS(Socket3DGizmo);
        GDREGISTER_CLASS(StagedClusterNode3D);
        GDREGISTER_CLASS(FormScaffoldNode3D);
        GDREGISTER_CLASS(FormScaffoldGizmo);

        // --- Parametric & Bio Containers (12; bases before derived) ---
        GDREGISTER_CLASS(Container3D);
        GDREGISTER_CLASS(BoxContainer3D);
        GDREGISTER_CLASS(GridContainer3D);
        GDREGISTER_CLASS(RadialContainer3D);
        GDREGISTER_CLASS(SplineContainer3D);
        GDREGISTER_CLASS(ProportionContainer3D);
        GDREGISTER_CLASS(SymmetricalContainer3D);
        GDREGISTER_CLASS(ChainContainer3D);
        GDREGISTER_CLASS(BranchingContainer3D);
        GDREGISTER_CLASS(MetamorphicContainer3D);
        GDREGISTER_CLASS(SemanticStructure3D);
        GDREGISTER_CLASS(ParametricAssemblyNode3D);

        // --- Runtime Authoring Controls & Composer Workspace (4) ---
        GDREGISTER_CLASS(BlueprintPreviewSurface);
        GDREGISTER_CLASS(BlueprintEditorControl);
        GDREGISTER_CLASS(FormScaffoldControl);
        GDREGISTER_CLASS(DesignComposer);

        // --- DOD Task Domain Registration ---
        register_design_task_domain();

        // --- Fluid Tier 2 ProjectTools Staging Skeleton Contribution ---
        ProjectManifestContribution staging_contrib;
        staging_contrib.plugin_id = godot::StringName("IdeamDesignStaging");
        staging_contrib.display_tab = "Design Staging";
        staging_contrib.sort_order = 35;
        staging_contrib.build_manifest = []() -> godot::Ref<ProjectModuleManifest> {
            godot::Ref<ProjectModuleManifest> m;
            m.instantiate();
            m->set_module_id("IdeamDesignStaging");
            m->set_display_name("Causal Staging Skeletons");
            m->set_plugin_domain("Design Staging");
            m->set_description("Starter 3-socket StagedClusterNode3D skeleton scene (no hardcoded props).");
            m->add_folder("scenes/staging");

            godot::Ref<ProjectSceneSpec> scene_spec;
            scene_spec.instantiate();
            scene_spec->set_target_folder("scenes/staging");
            scene_spec->set_scene_name("StarterStagedCluster");

            godot::Ref<ProjectSceneNodeSpec> root;
            root.instantiate();
            root->set_node_name("StarterStagedCluster");
            root->set_node_class("StagedClusterNode3D");

            auto add_sock = [&](const char *p_sock_name) {
                godot::Ref<ProjectSceneNodeSpec> sock;
                sock.instantiate();
                sock->set_node_name(p_sock_name);
                sock->set_node_class("Socket3D");
                root->add_sub_node(sock);
            };
            add_sock("SetupSocket");
            add_sock("TriggerSocket");
            add_sock("AftermathSocket");

            scene_spec->set_root_node(root);
            m->add_scene_spec(scene_spec);
            return m;
        };
        IdeamProjectContributionRegistry::get_singleton().register_manifest_contribution(staging_contrib);
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(DesignInspector);
        GDREGISTER_CLASS(IdeamDesignPlugin);
    }
#endif
}

void unregister_design_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        IdeamProjectContributionRegistry::get_singleton().unregister_plugin(godot::StringName("IdeamDesignStaging"));
        unregister_design_task_domain();
    }
}

} // namespace ideam::godot_ext
