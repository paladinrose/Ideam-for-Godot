#include "godot/climatology/climatology_registration.h"

#include "godot/climatology/climatology_task_host.h"
#include "godot/climatology/climatology_task_registration.h"
#include "godot/climatology/climatology_weather_gizmo.h"
#include "godot/climatology/climatology_weather_resource.h"
#include "godot/climatology/data_oriented_climatology.h"
#include "godot/climatology/ui/climatology_synoptic_map_preview_canvas.h"
#include "godot/climatology/ui/thermodynamic_sounding_skewt_control.h"

#ifdef TOOLS_ENABLED
#include "godot/climatology/editor/climatology_inspector.h"
#include "godot/climatology/ideam_climatology_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_climatology_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(ClimatologySeedProfileResource);
        GDREGISTER_CLASS(TornadoVortexProfileResource);
        GDREGISTER_CLASS(ClimatologyAtmosphereResource);
        GDREGISTER_CLASS(ClimatologyWeatherNode3D);
        GDREGISTER_CLASS(ClimatologyWeatherGizmo);
        GDREGISTER_CLASS(DataOrientedClimatology);
        GDREGISTER_CLASS(ClimatologyTaskHost);
        GDREGISTER_CLASS(ClimatologySynopticMapPreviewCanvas);
        GDREGISTER_CLASS(ThermodynamicSoundingSkewTControl);

        register_climatology_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(ClimatologyInspector);
        GDREGISTER_CLASS(IdeamClimatologyPlugin);
    }
#endif
}

void unregister_climatology_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_climatology_task_domain();
    }
}

} // namespace ideam::godot_ext
