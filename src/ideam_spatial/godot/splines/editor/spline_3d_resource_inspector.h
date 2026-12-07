#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file spline_3d_resource_inspector.h
 * @brief `EditorInspectorPlugin` mounting `Spline3DControl` for `Spline3DResource` assets.
 */

#include "export.h"
#include "godot/splines/editor/spline_editor_inspector_base.h"

namespace ideam::godot_ext {

/**
 * @brief Inspector plugin embedding `Spline3DControl` for 3D spline resources.
 */
class IDEAM_SPATIAL_API Spline3DResourceInspector : public SplineEditorInspectorBase {
    GDCLASS(Spline3DResourceInspector, SplineEditorInspectorBase)

protected:
    static void _bind_methods();

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;

public:
    Spline3DResourceInspector();
    ~Spline3DResourceInspector() override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
