#include "godot/mesh/mesh_registration.h"

#include "godot/mesh/mesh_task_registration.h"
#include "godot/mesh/octahedral_impostor_atlas.h"
#include "godot/mesh/surface_mesh_upload.h"
#include "godot/mesh/ui/octahedral_impostor_editor_control.h"

#ifdef TOOLS_ENABLED
#include "godot/mesh/editor/octahedral_impostor_atlas_inspector.h"
#endif

namespace ideam::godot_ext {

void register_mesh_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(SurfaceMeshUpload);
        GDREGISTER_CLASS(OctahedralImpostorAtlas);
        GDREGISTER_CLASS(OctahedralImpostorTurntablePreview);
        GDREGISTER_CLASS(OctahedralImpostorEditorControl);
        register_mesh_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(OctahedralImpostorAtlasInspector);
    }
#endif
}

void unregister_mesh_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_mesh_task_domain();
    }
}

} // namespace ideam::godot_ext
