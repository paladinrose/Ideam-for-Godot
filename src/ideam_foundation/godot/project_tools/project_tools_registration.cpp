#include "godot/project_tools/project_tools_registration.h"

#include "godot/project_tools/ideam_project_contribution_registry.h"
#include "godot/project_tools/ideam_project_plugin.h"
#include "godot/project_tools/plugin_dependency_manifest.h"
#include "godot/project_tools/project_blueprint_resource.h"
#include "godot/project_tools/project_scaffold_engine.h"
#include "godot/project_tools/ui/class_picker_dialog.h"
#include "godot/project_tools/ui/project_blueprint_editor.h"
#include "godot/project_tools/ui/project_workspace.h"

namespace ideam::godot_ext {

void register_project_tools_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(ProjectScriptSpec);
        GDREGISTER_CLASS(ProjectResourceSpec);
        GDREGISTER_CLASS(ProjectSceneNodeSpec);
        GDREGISTER_CLASS(ProjectSceneSpec);
        GDREGISTER_CLASS(ProjectSettingPatch);
        GDREGISTER_CLASS(ProjectModuleManifest);
        GDREGISTER_CLASS(ProjectBlueprintResource);
        GDREGISTER_CLASS(PluginDependencyEntry);
        GDREGISTER_CLASS(PluginDependencyManifest);
        GDREGISTER_CLASS(ProjectScaffoldEngine);
    }
#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(ClassPickerDialog);
        GDREGISTER_CLASS(ProjectBlueprintEditor);
        GDREGISTER_CLASS(ProjectWorkspace);
        GDREGISTER_CLASS(IdeamProjectPlugin);
    }
#endif
}

void unregister_project_tools_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        IdeamProjectContributionRegistry::get_singleton().clear();
    }
}

} // namespace ideam::godot_ext
