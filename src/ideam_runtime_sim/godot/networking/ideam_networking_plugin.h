#pragma once

/**
 * @file ideam_networking_plugin.h
 * @brief `#ifdef TOOLS_ENABLED` `EditorPlugin` registering `NetworkWireSchemaInspector`
 *        and the neutral `"ideam.networking.coordinator"` `ToolRegistry` service hook.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/networking/editor/network_wire_schema_inspector.h"

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor plugin integrating `IdeamNetworking` inspector visualizations and service hooks.
 */
class IDEAM_RUNTIME_SIM_API IdeamNetworkingPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamNetworkingPlugin, IdeamEditorPlugin)

private:
    godot::Ref<NetworkWireSchemaInspector> wire_schema_inspector_;

protected:
    static void _bind_methods();

public:
    IdeamNetworkingPlugin() = default;
    ~IdeamNetworkingPlugin() override = default;

    void _enter_tree() override;
    void _exit_tree() override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
