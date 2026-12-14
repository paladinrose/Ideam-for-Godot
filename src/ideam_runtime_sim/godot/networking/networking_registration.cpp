#include "godot/networking/networking_registration.h"

#include "godot/networking/data_oriented_networking.h"
#include "godot/networking/network_rollback_buffer_resource.h"
#include "godot/networking/network_transport_bridge.h"
#include "godot/networking/network_wire_field_resource.h"
#include "godot/networking/network_wire_schema_resource.h"
#include "godot/networking/networking_task_registration.h"

#ifdef TOOLS_ENABLED
#include "godot/networking/editor/network_wire_schema_inspector.h"
#include "godot/networking/ideam_networking_plugin.h"
#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_networking_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(NetworkWireFieldResource);
        GDREGISTER_CLASS(NetworkWireSchemaResource);
        GDREGISTER_CLASS(NetworkRollbackBufferResource);
        GDREGISTER_CLASS(NetworkTransportBridge);
        GDREGISTER_CLASS(DataOrientedNetworking);
        register_networking_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(NetworkWireSchemaInspector);
        GDREGISTER_CLASS(IdeamNetworkingPlugin);
        godot::EditorPlugins::add_by_type<IdeamNetworkingPlugin>();
    }
#endif
}

void unregister_networking_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_networking_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        godot::EditorPlugins::remove_by_type<IdeamNetworkingPlugin>();
    }
#endif
}

} // namespace ideam::godot_ext
