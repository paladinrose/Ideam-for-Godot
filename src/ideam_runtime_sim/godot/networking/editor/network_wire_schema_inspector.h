#pragma once

/**
 * @file network_wire_schema_inspector.h
 * @brief `#ifdef TOOLS_ENABLED` `EditorInspectorPlugin` rendering live wire bit-budgets,
 *        preset builders, and `strict_ieee` determinism status for `NetworkWireSchemaResource`
 *        and `DataOrientedNetworking`.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor inspector plugin visualizing wire layout bit budgets and deterministic readiness.
 */
class IDEAM_RUNTIME_SIM_API NetworkWireSchemaInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(NetworkWireSchemaInspector, IdeamEditorInspectorPlugin)

private:
    godot::ObjectID current_object_id_;

    void _on_apply_preset_pressed(int p_preset_id);

protected:
    static void _bind_methods();

public:
    NetworkWireSchemaInspector() = default;
    ~NetworkWireSchemaInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
