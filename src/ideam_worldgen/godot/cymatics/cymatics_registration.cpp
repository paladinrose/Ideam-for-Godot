#include "godot/cymatics/cymatics_registration.h"

#include "godot/cymatics/cymatic_map.h"
#include "godot/cymatics/cymatics_task_host.h"
#include "godot/cymatics/cymatics_task_registration.h"
#include "godot/cymatics/data_oriented_cymatics.h"
#include "godot/cymatics/jukebox_resource.h"
#include "godot/cymatics/music_zone_gizmo.h"

#ifdef TOOLS_ENABLED
#include "godot/cymatics/editor/cymatics_inspector.h"
#include "godot/cymatics/ideam_cymatics_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_cymatics_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(CymaticMap);
        GDREGISTER_CLASS(JukeboxResource);
        GDREGISTER_CLASS(MusicZoneNode3D);
        GDREGISTER_CLASS(MusicZoneGizmo);
        GDREGISTER_CLASS(DataOrientedCymatics);
        GDREGISTER_CLASS(CymaticsTaskHost);

        register_cymatics_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(CymaticsEditorInspectorPlugin);
        GDREGISTER_CLASS(IdeamCymaticsPlugin);
    }
#endif
}

void unregister_cymatics_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        MusicZoneNode3D::clear_global_playlist_stack();
        unregister_cymatics_task_domain();
    }
}

} // namespace ideam::godot_ext
