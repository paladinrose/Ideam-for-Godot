#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file spline_2d_resource_inspector.h
 * @brief `EditorInspectorPlugin` mounting `Spline2DControl` for `Spline2DResource` assets.
 */

#include "export.h"
#include "godot/splines/editor/spline_editor_inspector_base.h"

namespace ideam::godot_ext {

/**
 * @brief Inspector plugin embedding `Spline2DControl` and `Spline2DCanvas`.
 */
class IDEAM_SPATIAL_API Spline2DResourceInspector : public SplineEditorInspectorBase {
    GDCLASS(Spline2DResourceInspector, SplineEditorInspectorBase)

protected:
    static void _bind_methods();

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;

public:
    Spline2DResourceInspector();
    ~Spline2DResourceInspector() override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
