#include "godot/cinematography/cinematography_registration.h"

#include "godot/cinematography/camera_lens_profile_resource.h"
#include "godot/cinematography/camera_rig_3d.h"
#include "godot/cinematography/cinematography_task_registration.h"
#include "godot/cinematography/data_oriented_cinematography.h"
#include "godot/cinematography/layered_camera_rig_3d.h"
#include "godot/cinematography/shadow_node_3d.h"
#include "godot/tools/tool_registry.h"

#ifdef TOOLS_ENABLED
#include "godot/cinematography/editor/cinematography_inspector.h"
#include "godot/cinematography/ideam_cinematography_plugin.h"
#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif

#include <godot_cpp/core/class_db.hpp>

#include <utility>

namespace ideam::godot_ext {

namespace {
constexpr const char *RUNTIME_CINEMATOGRAPHY_PROVIDER = "IdeamCinematographyRuntime";
constexpr const char *CINEMATOGRAPHY_QUERY_SERVICE_ID = "ideam.cinematography.query";
} // namespace

void register_cinematography_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(CameraLensProfileResource);
        GDREGISTER_CLASS(ShadowNode3D);
        GDREGISTER_CLASS(LayeredCameraRig3D);
        GDREGISTER_CLASS(CameraRig3D);
        GDREGISTER_CLASS(DataOrientedCinematography);
        register_cinematography_task_domain();

        ToolServiceHook query_hook;
        query_hook.service_id  = godot::StringName(CINEMATOGRAPHY_QUERY_SERVICE_ID);
        query_hook.provider_id = godot::StringName(RUNTIME_CINEMATOGRAPHY_PROVIDER);
        query_hook.priority    = 50;
        query_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            (void)p_args;
            DataOrientedCinematography *coord = DataOrientedCinematography::get_active_coordinator();
            if (!coord) {
                return godot::Variant();
            }
            if (p_action == godot::StringName("get_frustum_planes")) {
                return coord->get_active_frustum_planes();
            }
            if (p_action == godot::StringName("get_active_pose")) {
                return coord->get_active_camera_pose();
            }
            if (p_action == godot::StringName("is_xr_active")) {
                return coord->is_xr_active();
            }
            if (p_action == godot::StringName("get_telemetry")) {
                return coord->get_telemetry();
            }
            return godot::Variant();
        };
        ToolRegistry::get_singleton().register_service(std::move(query_hook));
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(CinematographyInspector);
        GDREGISTER_CLASS(IdeamCinematographyPlugin);
        godot::EditorPlugins::add_by_type<IdeamCinematographyPlugin>();
    }
#endif
}

void unregister_cinematography_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ToolRegistry::get_singleton().unregister_provider_services(godot::StringName(RUNTIME_CINEMATOGRAPHY_PROVIDER));
        unregister_cinematography_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        godot::EditorPlugins::remove_by_type<IdeamCinematographyPlugin>();
    }
#endif
}

} // namespace ideam::godot_ext
