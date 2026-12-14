#include "godot/vfx/vfx_registration.h"

#include "core/streaming/streaming_contract_types.h"
#include "godot/tools/tool_registry.h"
#include "godot/vfx/data_oriented_vfx.h"
#include "godot/vfx/vfx_field_volume_3d.h"
#include "godot/vfx/vfx_particle_emitter_3d.h"
#include "godot/vfx/vfx_particle_profile_resource.h"
#include "godot/vfx/vfx_particle_streaming_handler.h"
#include "godot/vfx/vfx_task_registration.h"
#include "godot/vfx/vfx_trail_ribbon_3d.h"

#ifdef TOOLS_ENABLED
#include "godot/vfx/editor/vfx_inspector.h"
#include "godot/vfx/ideam_vfx_plugin.h"
#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif

#include <godot_cpp/core/class_db.hpp>

#include <utility>

namespace ideam::godot_ext {

namespace {
constexpr const char *RUNTIME_VFX_PROVIDER              = "IdeamVFXRuntime";
constexpr const char *VFX_QUERY_SERVICE_ID              = "ideam.vfx.query";
constexpr const char *VFX_PARTICLE_STREAMING_EXT_ID     = "ideam.vfx.particle_streaming_ext";
} // namespace

void register_vfx_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(VfxParticleProfileResource);
        GDREGISTER_CLASS(VfxFieldVolume3D);
        GDREGISTER_CLASS(VfxParticleEmitter3D);
        GDREGISTER_CLASS(VfxTrailRibbon3D);
        GDREGISTER_CLASS(DataOrientedVFX);
        register_vfx_task_domain();

        auto &reg = ToolRegistry::get_singleton();

        // 1. Register D1.5a2 IStreamingChannelHandler for "vfx_particles"
        ToolServiceHook stream_handler_hook;
        stream_handler_hook.service_id  = godot::StringName(godot::String(core::STREAMING_HANDLER_SERVICE_PREFIX) + "vfx_particles");
        stream_handler_hook.provider_id = godot::StringName(RUNTIME_VFX_PROVIDER);
        stream_handler_hook.priority    = 40;
        stream_handler_hook.service_ptr = &VfxParticleStreamingHandler::get_singleton();
        stream_handler_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            (void)p_args;
            if (p_action == godot::StringName("get_stats")) {
                return VfxParticleStreamingHandler::get_singleton().get_stats();
            }
            return godot::Variant();
        };
        reg.register_service(std::move(stream_handler_hook));

        // 2. Register invoke-only VFX extension hook (service_ptr = nullptr to prevent foreign pointer casts across DLLs)
        ToolServiceHook ext_hook;
        ext_hook.service_id  = godot::StringName(VFX_PARTICLE_STREAMING_EXT_ID);
        ext_hook.provider_id = godot::StringName(RUNTIME_VFX_PROVIDER);
        ext_hook.priority    = 50;
        ext_hook.service_ptr = nullptr;
        ext_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            if (p_action == godot::StringName("resolve_tier_params")) {
                return VfxParticleStreamingHandler::resolve_tier_params(static_cast<int32_t>(p_args.get("tier", 0)));
            }
            if (p_action == godot::StringName("get_streaming_stats")) {
                return VfxParticleStreamingHandler::get_singleton().get_stats();
            }
            if (DataOrientedVFX *coord = DataOrientedVFX::get_active_coordinator()) {
                if (p_action == godot::StringName("sample_field_velocity")) {
                    const godot::Vector3 pos = p_args.get("position", godot::Vector3());
                    return coord->sample_combined_field_velocity(pos);
                }
                if (p_action == godot::StringName("get_telemetry")) {
                    return coord->get_telemetry();
                }
            }
            return godot::Variant();
        };
        reg.register_service(std::move(ext_hook));

        // 3. Register runtime IdeamVFX query service
        ToolServiceHook query_hook;
        query_hook.service_id  = godot::StringName(VFX_QUERY_SERVICE_ID);
        query_hook.provider_id = godot::StringName(RUNTIME_VFX_PROVIDER);
        query_hook.priority    = 50;
        query_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            if (p_action == godot::StringName("get_streaming_stats")) {
                return VfxParticleStreamingHandler::get_singleton().get_stats();
            }
            DataOrientedVFX *coord = DataOrientedVFX::get_active_coordinator();
            if (!coord) {
                return godot::Variant();
            }
            if (p_action == godot::StringName("sample_field_velocity")) {
                const godot::Vector3 pos = p_args.get("position", godot::Vector3());
                return coord->sample_combined_field_velocity(pos);
            }
            if (p_action == godot::StringName("get_telemetry")) {
                return coord->get_telemetry();
            }
            return godot::Variant();
        };
        reg.register_service(std::move(query_hook));
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(VfxInspector);
        GDREGISTER_CLASS(IdeamVfxPlugin);
        godot::EditorPlugins::add_by_type<IdeamVfxPlugin>();
    }
#endif
}

void unregister_vfx_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ToolRegistry::get_singleton().unregister_provider_services(godot::StringName(RUNTIME_VFX_PROVIDER));
        unregister_vfx_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        godot::EditorPlugins::remove_by_type<IdeamVfxPlugin>();
    }
#endif
}

} // namespace ideam::godot_ext
