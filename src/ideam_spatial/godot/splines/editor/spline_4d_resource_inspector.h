#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file spline_4d_resource_inspector.h
 * @brief `EditorInspectorPlugin` mounting `Spline4DControl` and `ColorSplineControl`.
 */

#include "export.h"
#include "godot/splines/editor/spline_editor_inspector_base.h"

namespace ideam::godot_ext {

/**
 * @brief Inspector plugin embedding 4D spatial/color spline controls.
 */
class IDEAM_SPATIAL_API Spline4DResourceInspector : public SplineEditorInspectorBase {
    GDCLASS(Spline4DResourceInspector, SplineEditorInspectorBase)

protected:
    static void _bind_methods();

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;

public:
    Spline4DResourceInspector();
    ~Spline4DResourceInspector() override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
