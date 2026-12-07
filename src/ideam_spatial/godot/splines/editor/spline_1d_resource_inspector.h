#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file spline_1d_resource_inspector.h
 * @brief `EditorInspectorPlugin` mounting `Spline1DControl` for `Spline1DResource` assets.
 */

#include "export.h"
#include "godot/splines/editor/spline_editor_inspector_base.h"

namespace ideam::godot_ext {

/**
 * @brief Inspector plugin embedding `Spline1DControl` and `Spline1DEqualizerCanvas`.
 */
class IDEAM_SPATIAL_API Spline1DResourceInspector : public SplineEditorInspectorBase {
    GDCLASS(Spline1DResourceInspector, SplineEditorInspectorBase)

protected:
    static void _bind_methods();

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;

public:
    Spline1DResourceInspector();
    ~Spline1DResourceInspector() override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
