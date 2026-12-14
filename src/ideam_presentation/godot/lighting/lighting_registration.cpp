#include "godot/lighting/lighting_registration.h"

#include "godot/lighting/data_oriented_lighting.h"
#include "godot/lighting/light_flicker_profile_resource.h"
#include "godot/lighting/light_probe_grid_3d.h"
#include "godot/lighting/light_source_3d.h"
#include "godot/lighting/lighting_task_registration.h"
#include "godot/lighting/lightmap_swapper.h"
#include "godot/tools/tool_registry.h"

#ifdef TOOLS_ENABLED
#include "godot/lighting/editor/lighting_inspector.h"
#include "godot/lighting/ideam_lighting_plugin.h"
#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif

#include <godot_cpp/core/class_db.hpp>

#include <utility>

namespace ideam::godot_ext {

namespace {
constexpr const char *RUNTIME_LIGHTING_PROVIDER = "IdeamLightingRuntime";
constexpr const char *LIGHTING_QUERY_SERVICE_ID = "ideam.lighting.query";
} // namespace

void register_lighting_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(LightFlickerProfileResource);
        GDREGISTER_CLASS(LightSource3D);
        GDREGISTER_CLASS(LightmapSwapper);
        GDREGISTER_CLASS(LightProbeGrid3D);
        GDREGISTER_CLASS(DataOrientedLighting);
        register_lighting_task_domain();

        ToolServiceHook query_hook;
        query_hook.service_id  = godot::StringName(LIGHTING_QUERY_SERVICE_ID);
        query_hook.provider_id = godot::StringName(RUNTIME_LIGHTING_PROVIDER);
        query_hook.priority    = 50;
        query_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            DataOrientedLighting *coord = DataOrientedLighting::get_active_coordinator();
            if (!coord) {
                return godot::Variant();
            }
            if (p_action == godot::StringName("sample_irradiance")) {
                const godot::Vector3 pos = p_args.get("position", godot::Vector3());
                const godot::Vector3 nrm = p_args.get("normal", godot::Vector3(0.0f, 1.0f, 0.0f));
                return coord->sample_sh_irradiance(pos, nrm);
            }
            if (p_action == godot::StringName("get_telemetry")) {
                return coord->get_telemetry();
            }
            if (p_action == godot::StringName("get_gpu_ssbo_rid")) {
                return coord->get_gpu_light_ssbo_rid();
            }
            return godot::Variant();
        };
        ToolRegistry::get_singleton().register_service(std::move(query_hook));
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(LightingInspector);
        GDREGISTER_CLASS(IdeamLightingPlugin);
        godot::EditorPlugins::add_by_type<IdeamLightingPlugin>();
    }
#endif
}

void unregister_lighting_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ToolRegistry::get_singleton().unregister_provider_services(godot::StringName(RUNTIME_LIGHTING_PROVIDER));
        unregister_lighting_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        godot::EditorPlugins::remove_by_type<IdeamLightingPlugin>();
    }
#endif
}

} // namespace ideam::godot_ext
