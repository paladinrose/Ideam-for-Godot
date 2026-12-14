#ifdef TOOLS_ENABLED

#include "godot/networking/ideam_networking_plugin.h"

#include "godot/networking/networking_task_registration.h"
#include "godot/tools/tool_registry.h"

namespace ideam::godot_ext {

namespace {
constexpr const char *NETWORKING_COORDINATOR_SERVICE_ID = "ideam.networking.coordinator";
} // namespace

void IdeamNetworkingPlugin::_bind_methods() {}

void IdeamNetworkingPlugin::_enter_tree() {
    validate_script_templates();
    set_plugin_active("IdeamNetworking", true);
    register_to_ecosystem("TaskManifests", "IdeamNetworking", godot::String(NETWORKING_TASK_MANIFEST_PATH));

    wire_schema_inspector_.instantiate();
    wire_schema_inspector_->set_tool_context(get_or_create_plugin_tool_context());
    add_inspector_plugin(wire_schema_inspector_);

    ToolServiceHook hook;
    hook.service_id  = godot::StringName(NETWORKING_COORDINATOR_SERVICE_ID);
    hook.provider_id = godot::StringName("IdeamNetworking");
    hook.service_ptr = this;
    ToolRegistry::get_singleton().register_service(std::move(hook));
}

void IdeamNetworkingPlugin::_exit_tree() {
    ToolRegistry::get_singleton().unregister_provider_services(godot::StringName("IdeamNetworking"));
    if (wire_schema_inspector_.is_valid()) {
        remove_inspector_plugin(wire_schema_inspector_);
        wire_schema_inspector_.unref();
    }
    set_plugin_active("IdeamNetworking", false);
    IdeamEditorPlugin::_exit_tree();
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
