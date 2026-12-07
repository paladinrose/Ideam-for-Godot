#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file wallpaper_tiling_resource_inspector.h
 * @brief `EditorInspectorPlugin` for `WallpaperTilingResource` mounting `WallpaperTilingControl`.
 *
 * @note Thread-safety: Editor inspector plugins run on the Godot main thread.
 */

#include "export.h"
#include "godot/tiles/editor/tiling_editor_inspector_base.h"

namespace ideam::godot_ext {

/**
 * @brief Godot `EditorInspectorPlugin` for `WallpaperTilingResource`.
 */
class IDEAM_SPATIAL_API WallpaperTilingResourceInspector : public TilingEditorInspectorBase {
    GDCLASS(WallpaperTilingResourceInspector, TilingEditorInspectorBase)

protected:
    static void _bind_methods();

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;

public:
    WallpaperTilingResourceInspector();
    ~WallpaperTilingResourceInspector() override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
