#include "godot/vr/vr_registration.h"

#include "godot/vr/ideam_vr_debugger_plugin.h"
#include "godot/vr/ideam_vr_plugin.h"
#include "godot/vr/ideam_vr_spatial_rig_3d.h"
#include "godot/vr/ideam_xr_session_coordinator.h"
#include "godot/vr/runtime_scene_tree_control.h"
#include "godot/vr/spatial_divergence_monitor_3d.h"
#include "godot/vr/spatial_divergence_profile.h"
#include "godot/vr/spatial_scene_tree_visualizer_3d.h"

namespace ideam::godot_ext {

void register_vr_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(IdeamXRSessionCoordinator);
        GDREGISTER_CLASS(RuntimeSceneTreeControl);
        GDREGISTER_CLASS(SpatialSceneTreeVisualizer3D);
        GDREGISTER_CLASS(IdeamVRSpatialRig3D);
        GDREGISTER_CLASS(SpatialDivergenceProfile);
        GDREGISTER_CLASS(SpatialDivergenceMonitor3D);
    }
#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(IdeamVRDebuggerPlugin);
        GDREGISTER_CLASS(IdeamVRPlugin);
    }
#endif
}

void unregister_vr_types(godot::ModuleInitializationLevel p_level) {
    (void)p_level;
}

} // namespace ideam::godot_ext
