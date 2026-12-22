#include "godot/mesh/mesh_registration.h"

#include "godot/mesh/mesh_task_registration.h"
#include "godot/mesh/octahedral_impostor_atlas.h"
#include "godot/mesh/surface_mesh_upload.h"

namespace ideam::godot_ext {

void register_mesh_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(SurfaceMeshUpload);
        GDREGISTER_CLASS(OctahedralImpostorAtlas);
        register_mesh_task_domain();
    }
}

void unregister_mesh_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_mesh_task_domain();
    }
}

} // namespace ideam::godot_ext
