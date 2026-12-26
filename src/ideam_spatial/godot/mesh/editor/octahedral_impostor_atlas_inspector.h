#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file octahedral_impostor_atlas_inspector.h
 * @brief Custom `EditorInspectorPlugin` mounting `OctahedralImpostorEditorControl` for
 *        `OctahedralImpostorAtlas` resources.
 */

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/classes/object.hpp>

namespace ideam::godot_ext {

/**
 * @brief EditorInspectorPlugin mounting the bake button, turntable preview, and sheet previews.
 */
class IDEAM_SPATIAL_API OctahedralImpostorAtlasInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(OctahedralImpostorAtlasInspector, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods() {}

public:
    OctahedralImpostorAtlasInspector() = default;
    ~OctahedralImpostorAtlasInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
