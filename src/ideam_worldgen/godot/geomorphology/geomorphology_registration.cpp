#include "godot/geomorphology/geomorphology_registration.h"

#include "godot/geomorphology/data_oriented_geomorphology.h"
#include "godot/geomorphology/geomorphology_task_host.h"
#include "godot/geomorphology/geomorphology_task_registration.h"
#include "godot/geomorphology/geomorphology_terrain_gizmo.h"
#include "godot/geomorphology/geomorphology_terrain_resource.h"
#include "godot/geomorphology/ui/geomorphology_map_layer_preview_canvas.h"
#include "godot/geomorphology/ui/planetary_systems_modeler.h"
#include "godot/geomorphology/ui/stratigraphic_column_inspector_control.h"

#ifdef TOOLS_ENABLED
#include "godot/geomorphology/editor/geomorphology_inspector.h"
#include "godot/geomorphology/ideam_geomorphology_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_geomorphology_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(GeomorphologySeedProfileResource);
        GDREGISTER_CLASS(LithologyStratumResource);
        GDREGISTER_CLASS(GeomorphologyTerrainResource);
        GDREGISTER_CLASS(GeomorphologyTerrainNode3D);
        GDREGISTER_CLASS(GeomorphologyTerrainGizmo);
        GDREGISTER_CLASS(DataOrientedGeomorphology);
        GDREGISTER_CLASS(GeomorphologyTaskHost);
        GDREGISTER_CLASS(GeomorphologyMapLayerPreviewCanvas);
        GDREGISTER_CLASS(StratigraphicColumnInspectorControl);
        GDREGISTER_CLASS(PlanetarySystemsModeler);

        register_geomorphology_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(GeomorphologyInspector);
        GDREGISTER_CLASS(IdeamGeomorphologyPlugin);
    }
#endif
}

void unregister_geomorphology_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_geomorphology_task_domain();
    }
}

} // namespace ideam::godot_ext
