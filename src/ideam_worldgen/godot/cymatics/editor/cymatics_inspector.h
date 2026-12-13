#pragma once

/**
 * @file cymatics_inspector.h
 * @brief EditorInspectorPlugin previewing `CymaticMap` live inside a `HeatmapGrid`
 *        (`src/ideam_worldgen/godot/cymatics/editor/`).
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor-only inspector plugin rendering a live `HeatmapGrid` preview for `CymaticMap`.
 */
class IDEAM_WORLDGEN_API CymaticsEditorInspectorPlugin : public IdeamEditorInspectorPlugin {
    GDCLASS(CymaticsEditorInspectorPlugin, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods();

public:
    CymaticsEditorInspectorPlugin()           = default;
    ~CymaticsEditorInspectorPlugin() override = default;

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
    ) override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
