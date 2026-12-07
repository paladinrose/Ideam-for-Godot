#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file composite_tiling_resource_inspector.h
 * @brief `EditorInspectorPlugin` for `CompositeTilingResource` mounting `CompositeTilingControl`.
 *
 * @note Thread-safety: Editor inspector plugins run on the Godot main thread.
 */

#include "export.h"
#include "godot/tiles/editor/tiling_editor_inspector_base.h"

namespace ideam::godot_ext {

/**
 * @brief Godot `EditorInspectorPlugin` for `CompositeTilingResource`.
 */
class IDEAM_SPATIAL_API CompositeTilingResourceInspector : public TilingEditorInspectorBase {
    GDCLASS(CompositeTilingResourceInspector, TilingEditorInspectorBase)

protected:
    static void _bind_methods();

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;

public:
    CompositeTilingResourceInspector();
    ~CompositeTilingResourceInspector() override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
