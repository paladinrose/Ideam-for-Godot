#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file ideam_tiles_plugin.h
 * @brief Editor plugin entry point for `ideam_spatial/godot/tiles/`.
 *
 * Responsibilities:
 * - Manages the `"IdeamTiles"` active-plugin handshake in `res://.ideam_registry.cfg`.
 * - Registers the `"IdeamTiles"` `TaskDomainPack` with `IdeamTaskRegistry`.
 * - Publishes the neutral `IDEAM_EDITOR_UNDO_REDO_SERVICE_ID` hook in `ToolRegistry`.
 * - Registers `WallpaperTilingResourceInspector`, `CompositeTilingResourceInspector`,
 *   `HyperbolicPoincareTilingResourceInspector`, `SphericalGoldbergResourceInspector`,
 *   `GeodesicPlanetGizmo`, and `GeometryComposer` `"Tiles"` tab controls.
 *
 * @note Thread-safety: EditorPlugin callbacks execute exclusively on the Godot main thread.
 */

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/tiles/editor/composite_tiling_resource_inspector.h"
#include "godot/tiles/editor/wallpaper_tiling_resource_inspector.h"
#include "godot/tiles/hyperbolic_poincare_tiling_resource.h"
#include "godot/tiles/spherical_goldberg_polyhedron_resource.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Godot `EditorPlugin` managing IdeamTiles inspectors, gizmo, workspace controls, and domain tasks.
 */
class IDEAM_SPATIAL_API IdeamTilesPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamTilesPlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamTilesPlugin *singleton;

    static constexpr std::string_view TILES_SETTINGS_PATH =
        "res://addons/ideam_spatial/resources/project_tiles_settings.res";

    godot::Ref<WallpaperTilingResourceInspector> wallpaper_tiling_inspector_;
    godot::Ref<CompositeTilingResourceInspector> composite_tiling_inspector_;
    godot::Ref<HyperbolicPoincareTilingResourceInspector> hyperbolic_tiling_inspector_;
    godot::Ref<SphericalGoldbergResourceInspector> spherical_goldberg_inspector_;
    godot::Ref<GeodesicPlanetGizmo> geodesic_planet_gizmo_;

public:
    IdeamTilesPlugin();
    ~IdeamTilesPlugin() override;

    [[nodiscard]] static IdeamTilesPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    [[nodiscard]] godot::StringName get_plugin_domain_name() const {
        return godot::StringName("IdeamTiles");
    }
    void register_task_domain_pack();

    [[nodiscard]] bool is_geometry_handshake_available() const { return is_plugin_active("IdeamGeometry"); }
    [[nodiscard]] bool is_splines_handshake_available() const { return is_plugin_active("IdeamSplines"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }
    [[nodiscard]] bool is_games_handshake_available() const { return is_plugin_active("IdeamGames"); }

    static godot::EditorUndoRedoManager *get_static_undo_redo();
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
