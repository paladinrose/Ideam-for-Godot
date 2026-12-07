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
#include "godot/design/symmetrical_container_3d.h"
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
        unregister_design_task_domain();
    }
}

} // namespace ideam::godot_ext
