#include "godot/utilities/utilities_registration.h"

#include "godot/utilities/ideam_undo_redo.h"
#include "godot/utilities/node_retargeter.h"
#include "godot/utilities/signal_connector.h"

namespace ideam::godot_ext {

void register_utilities_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(IdeamUndoRedo);
        GDREGISTER_CLASS(NodeRetargeter);
        GDREGISTER_CLASS(SignalConnector);
    }
}

void unregister_utilities_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        IdeamUndoRedo::clear_commit_observers();
    }
}

} // namespace ideam::godot_ext
