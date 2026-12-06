#include "godot/editor/editor_registration.h"

#include "godot/editor/ideam_editor_inspector_plugin.h"
#include "godot/editor/ideam_editor_plugin.h"

namespace ideam::godot_ext {

void register_editor_types(godot::ModuleInitializationLevel p_level) {
#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(IdeamEditorPlugin);
        GDREGISTER_CLASS(IdeamEditorInspectorPlugin);
    }
#else
    (void)p_level;
#endif
}

void unregister_editor_types(godot::ModuleInitializationLevel p_level) {
    (void)p_level;
}

} // namespace ideam::godot_ext
