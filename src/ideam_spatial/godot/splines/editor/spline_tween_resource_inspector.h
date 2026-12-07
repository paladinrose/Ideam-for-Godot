#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file spline_tween_resource_inspector.h
 * @brief `EditorInspectorPlugin` mounting `SplineTweenerControl` for `SplineTweenResource` and `SplineTweener`.
 */

#include "export.h"
#include "godot/geometry/editor/geometry_editor_inspector_base.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Inspector plugin embedding `SplineTweenerControl` for spline tween assets and nodes.
 */
class IDEAM_SPATIAL_API SplineTweenResourceInspector : public GeometryEditorInspectorBase {
    GDCLASS(SplineTweenResourceInspector, GeometryEditorInspectorBase)

protected:
    static void _bind_methods() {}

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;
    [[nodiscard]] bool _is_managed_property(
        godot::Object *p_object,
        const godot::String &p_name
    ) const override;

public:
    SplineTweenResourceInspector() = default;
    ~SplineTweenResourceInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
