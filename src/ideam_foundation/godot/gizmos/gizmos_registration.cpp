#include "godot/gizmos/gizmos_registration.h"

#include "godot/gizmos/ideam_gizmo.h"
#include "godot/gizmos/ideam_gizmo_backend.h"
#include "godot/gizmos/ideam_gizmo_style_resolver.h"
#include "godot/gizmos/ideam_spatial_toolbar.h"
#include "godot/gizmos/ideam_viewport_3d_host.h"

namespace ideam::godot_ext {

void register_gizmos_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(IdeamGizmoStyleResolver);
        GDREGISTER_CLASS(IdeamGizmo);
        GDREGISTER_CLASS(IdeamViewportGizmoBackend);
        GDREGISTER_CLASS(IdeamGizmoSession);
        GDREGISTER_CLASS(IdeamSpatialToolbar);
        GDREGISTER_CLASS(IdeamViewport3DHost);
    }
#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(IdeamEditorGizmoAdapter);
    }
#endif
}

void unregister_gizmos_types(godot::ModuleInitializationLevel p_level) {
    (void)p_level;
}

} // namespace ideam::godot_ext
