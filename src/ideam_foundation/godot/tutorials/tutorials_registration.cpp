#include "godot/tutorials/tutorials_registration.h"

#include "godot/tutorials/copilot/tutorial_context_indexer.h"
#include "godot/tutorials/copilot/tutorial_slm_bridge.h"
#include "godot/tutorials/copilot/tutorial_tool_dispatcher.h"
#include "godot/tutorials/ideam_tutorials_plugin.h"
#include "godot/tutorials/resources/tutorial_resource.h"
#include "godot/tutorials/resources/tutorial_step_resource.h"
#include "godot/tutorials/tutorial_progress_tracker.h"
#include "godot/tutorials/ui/tutorial_checklist_dock.h"
#include "godot/tutorials/ui/tutorial_input_validator.h"
#include "godot/tutorials/ui/tutorial_macro_recorder.h"
#include "godot/tutorials/ui/tutorial_spotlight_overlay.h"

namespace ideam::godot_ext {

void register_tutorials_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(TutorialStepResource);
        GDREGISTER_CLASS(TutorialResource);
        GDREGISTER_CLASS(TutorialProgressTracker);
        GDREGISTER_CLASS(TutorialInputValidator);
        GDREGISTER_CLASS(TutorialMacroRecorder);
        GDREGISTER_CLASS(TutorialCalloutBubble);
        GDREGISTER_CLASS(TutorialSpotlightOverlay);
        GDREGISTER_CLASS(TutorialChecklistDock);
        GDREGISTER_CLASS(TutorialContextIndexer);
        GDREGISTER_CLASS(TutorialToolDispatcher);
        GDREGISTER_CLASS(TutorialSLMBridge);
    }
#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(IdeamTutorialsPlugin);
    }
#endif
}

void unregister_tutorials_types(godot::ModuleInitializationLevel p_level) {
    (void)p_level;
}

} // namespace ideam::godot_ext
