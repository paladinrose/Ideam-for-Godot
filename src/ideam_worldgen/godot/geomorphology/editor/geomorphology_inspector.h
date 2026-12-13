#pragma once

/**
 * @file geomorphology_inspector.h
 * @brief Editor-only `IdeamEditorInspectorPlugin` launcher for `GeomorphologyTerrainResource`
 *        and `GeomorphologyTerrainNode3D` -> opens in `PlanetarySystemsModeler`.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/resource.hpp>

namespace ideam::godot_ext {

/**
 * @brief Inspector launcher injecting an `"Open in PlanetarySystemsModeler"` button for terrain assets/nodes.
 */
class IDEAM_WORLDGEN_API GeomorphologyInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(GeomorphologyInspector, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods();

public:
    GeomorphologyInspector() = default;
    ~GeomorphologyInspector() override = default;

    void _on_open_in_planetary_modeler(const godot::Ref<godot::Resource> &p_resource);

    [[nodiscard]] godot::EditorUndoRedoManager *get_undo_redo() const override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;
    bool _parse_property(
        godot::Object *p_object,
        godot::Variant::Type p_type,
        const godot::String &p_name,
        godot::PropertyHint p_hint_type,
        const godot::String &p_hint_string,
        godot::BitField<godot::PropertyUsageFlags> p_usage_flags,
        bool p_wide
    ) override {
        (void)p_object;
        (void)p_type;
        (void)p_name;
        (void)p_hint_type;
        (void)p_hint_string;
        (void)p_usage_flags;
        (void)p_wide;
        return false;
    }
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
