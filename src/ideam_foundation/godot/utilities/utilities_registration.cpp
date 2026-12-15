#include "godot/utilities/utilities_registration.h"

#include "godot/controls/ideam_resource_link_control.h"
#include "godot/utilities/ideam_resource_link.h"
#include "godot/utilities/ideam_resource_registry.h"
#include "godot/utilities/ideam_undo_redo.h"
#include "godot/utilities/node_retargeter.h"
#include "godot/utilities/signal_connector.h"

#ifdef TOOLS_ENABLED
#include "godot/editor/ideam_link_inspector_plugin.h"
#endif

namespace ideam::godot_ext {

void register_utilities_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(IdeamUndoRedo);
        GDREGISTER_CLASS(IdeamResourceLink);
        GDREGISTER_CLASS(IdeamResourceLinkControl);
        GDREGISTER_CLASS(NodeRetargeter);
        GDREGISTER_CLASS(SignalConnector);
    }
#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(IdeamLinkEditorProperty);
        GDREGISTER_CLASS(IdeamLinkArrayEditorProperty);
        GDREGISTER_CLASS(IdeamLinkInspectorPlugin);
    }
#endif
}

void unregister_utilities_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        IdeamUndoRedo::clear_commit_observers();
        IdeamResourceRegistry::clear();
    }
}

} // namespace ideam::godot_ext
