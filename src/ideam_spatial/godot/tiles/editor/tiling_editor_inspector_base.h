#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file tiling_editor_inspector_base.h
 * @brief Base `EditorInspectorPlugin` for `IdeamTiles` resources, inheriting `ToolRegistry`-backed
 *        Undo/Redo injection and property filtering from `GeometryEditorInspectorBase`.
 *
 * @note Thread-safety: Editor inspector plugins are instantiated and called on the Godot main thread.
 */

#include "export.h"
#include "godot/geometry/editor/geometry_editor_inspector_base.h"

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Base `EditorInspectorPlugin` filtering managed tiling properties when custom controls mount.
 */
class IDEAM_SPATIAL_API TilingEditorInspectorBase : public GeometryEditorInspectorBase {
    GDCLASS(TilingEditorInspectorBase, GeometryEditorInspectorBase)

protected:
    static void _bind_methods();

    [[nodiscard]] bool _is_managed_property(
        godot::Object *p_object,
        const godot::String &p_name
    ) const override;

public:
    TilingEditorInspectorBase() = default;
    ~TilingEditorInspectorBase() override = default;

    void set_hide_managed_tiling_properties(bool p_hide) {
        set_hide_managed_geometry_properties(p_hide);
    }
    [[nodiscard]] bool get_hide_managed_tiling_properties() const noexcept {
        return get_hide_managed_geometry_properties();
    }

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
