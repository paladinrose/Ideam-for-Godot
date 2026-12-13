#include "godot/wave_function_collapse/wfc_registration.h"

#include "godot/wave_function_collapse/data_oriented_wfc.h"
#include "godot/wave_function_collapse/wfc_rule_tensor_resource.h"
#include "godot/wave_function_collapse/wfc_task_host.h"
#include "godot/wave_function_collapse/wfc_task_registration.h"

#ifdef TOOLS_ENABLED
#include "godot/wave_function_collapse/editor/wfc_rule_tensor_inspector.h"
#include "godot/wave_function_collapse/ideam_wave_function_collapse_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_wfc_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(WFCRuleTensorResource);
        GDREGISTER_CLASS(WFCSceneAnalyzer);
        GDREGISTER_CLASS(WFCSolverNode);
        GDREGISTER_CLASS(DataOrientedWaveFunctionCollapse);
        GDREGISTER_CLASS(WaveFunctionCollapseTaskHost);

        register_wfc_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(WFCRuleTensorInspector);
        GDREGISTER_CLASS(IdeamWaveFunctionCollapsePlugin);
    }
#endif
}

void unregister_wfc_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_wfc_task_domain();
    }
}

} // namespace ideam::godot_ext
