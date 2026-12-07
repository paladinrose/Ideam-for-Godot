#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file spline_editor_inspector_base.h
 * @brief Shared `EditorInspectorPlugin` base class for `SplineResource` assets.
 *
 * Extends `GeometryEditorInspectorBase` (`godot/geometry/editor/geometry_editor_inspector_base.h`)
 * so all 1D-4D spline inspectors automatically inherit `ToolRegistry`-backed `IdeamUndoRedo`
 * injection and managed property filtering.
 */

#include "export.h"
#include "godot/geometry/editor/geometry_editor_inspector_base.h"

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Base `EditorInspectorPlugin` filtering spline serialization arrays when custom controls mount.
 */
class IDEAM_SPATIAL_API SplineEditorInspectorBase : public GeometryEditorInspectorBase {
    GDCLASS(SplineEditorInspectorBase, GeometryEditorInspectorBase)

protected:
    static void _bind_methods();

    [[nodiscard]] bool _is_managed_property(
        godot::Object *p_object,
        const godot::String &p_name
    ) const override;

public:
    SplineEditorInspectorBase() = default;
    ~SplineEditorInspectorBase() override = default;

    void set_hide_managed_spline_properties(bool p_hide) {
        set_hide_managed_geometry_properties(p_hide);
    }
    [[nodiscard]] bool get_hide_managed_spline_properties() const noexcept {
        return get_hide_managed_geometry_properties();
    }

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
