#include "godot/ecology/ecology_registration.h"

#include "godot/ecology/data_oriented_ecology.h"
#include "godot/ecology/ecology_biosphere_gizmo.h"
#include "godot/ecology/ecology_biosphere_resource.h"
#include "godot/ecology/ecology_task_host.h"
#include "godot/ecology/ecology_task_registration.h"
#include "godot/ecology/ui/ecology_biome_map_preview_canvas.h"
#include "godot/ecology/ui/whittaker_ordination_and_trophic_control.h"

#ifdef TOOLS_ENABLED
#include "godot/ecology/editor/ecology_inspector.h"
#include "godot/ecology/ideam_ecology_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_ecology_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(EcologySeedProfileResource);
        GDREGISTER_CLASS(FloraGuildArchetypeResource);
        GDREGISTER_CLASS(EcologyBiosphereResource);
        GDREGISTER_CLASS(EcologyBiosphereNode3D);
        GDREGISTER_CLASS(EcologyBiosphereGizmo);
        GDREGISTER_CLASS(DataOrientedEcology);
        GDREGISTER_CLASS(EcologyTaskHost);
        GDREGISTER_CLASS(EcologyBiomeMapPreviewCanvas);
        GDREGISTER_CLASS(WhittakerOrdinationAndTrophicControl);

        register_ecology_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(EcologyInspector);
        GDREGISTER_CLASS(IdeamEcologyPlugin);
    }
#endif
}

void unregister_ecology_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_ecology_task_domain();
    }
}

} // namespace ideam::godot_ext
