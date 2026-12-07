#include "godot/surfaces/surfaces_registration.h"

#include "godot/surfaces/cad_surface_resources.h"
#include "godot/surfaces/coons_patch_3d_resource.h"
#include "godot/surfaces/nurbs_patch_3d_resource.h"
#include "godot/surfaces/spline_collider_builder.h"
#include "godot/surfaces/surface_mesh_node_3d.h"
#include "godot/surfaces/surface_network_resource.h"
#include "godot/surfaces/surface_patch_resource.h"
#include "godot/surfaces/ui/surface_patch_control.h"
#include "godot/surfaces/ui/surfaces_composer.h"

#ifdef TOOLS_ENABLED
#include "godot/surfaces/editor/surfaces_inspector.h"
#include "godot/surfaces/ideam_surfaces_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_surfaces_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        // --- Surface Patch & Network Resources (7; abstract base before concrete) ---
        GDREGISTER_ABSTRACT_CLASS(SurfacePatchResource);
        GDREGISTER_CLASS(NurbsPatch3DResource);
        GDREGISTER_CLASS(CoonsPatch3DResource);
        GDREGISTER_CLASS(LoftSurface3DResource);
        GDREGISTER_CLASS(RevolveSurface3DResource);
        GDREGISTER_CLASS(BirailSweepSurface3DResource);
        GDREGISTER_CLASS(SurfaceNetworkResource);

        // --- Collider Builder, 3D Node & Trans-Environment Gizmo (3) ---
        GDREGISTER_CLASS(SplineColliderBuilder);
        GDREGISTER_CLASS(SurfaceMeshNode3D);
        GDREGISTER_CLASS(SurfacePatchGizmo);

        // --- Runtime Authoring UI & Workspace (2) ---
        GDREGISTER_CLASS(SurfacePatchControl);
        GDREGISTER_CLASS(SurfacesComposer);
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(SurfacesInspector);
        GDREGISTER_CLASS(IdeamSurfacesPlugin);
    }
#endif
}

void unregister_surfaces_types(godot::ModuleInitializationLevel p_level) {
    (void)p_level;
}

} // namespace ideam::godot_ext
