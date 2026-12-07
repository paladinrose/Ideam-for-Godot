#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file ideam_geometry_plugin.h
 * @brief Editor plugin entry point for `ideam_spatial/godot/geometry/`.
 *
 * Responsibilities:
 * - Manages the `"IdeamGeometry"` active-plugin handshake in `res://.ideam_registry.cfg`.
 * - Registers the `"IdeamGeometry"` `TaskDomainPack` with `IdeamTaskRegistry`.
 * - Publishes the neutral `IDEAM_EDITOR_UNDO_REDO_SERVICE_ID` hook in `ToolRegistry`.
 * - Registers Geometry resource inspectors, `GeometryProjectorGizmo`, `GeometryComposer`
 *   workspace controls, and `CSGPolygonNode2D` tool descriptors.
 */

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/geometry/editor/geometry_editor_inspector_base.h"
#include "godot/geometry/geometry_projector_gizmo.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

class IDEAM_SPATIAL_API IdeamGeometryPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamGeometryPlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamGeometryPlugin *singleton;

    static constexpr std::string_view GEOMETRY_SETTINGS_PATH =
        "res://addons/ideam_spatial/resources/project_geometry_settings.res";

    godot::Ref<Polygon2DResourceInspector> polygon_2d_inspector;
    godot::Ref<VoronoiDiagram2DResourceInspector> voronoi_2d_inspector;
    godot::Ref<SDFGrid2DResourceInspector> sdf_grid_2d_inspector;
    godot::Ref<TensorField2DResourceInspector> tensor_field_2d_inspector;
    godot::Ref<GeometryProjectorGizmo> projector_gizmo_;

public:
    IdeamGeometryPlugin();
    ~IdeamGeometryPlugin() override;

    [[nodiscard]] static IdeamGeometryPlugin *get_singleton() noexcept { return singleton; }

    // --- EditorPlugin Lifecycle ---
    void _enter_tree() override;
    void _exit_tree() override;

    // --- Cross-Plugin Ecosystem & TaskDomainPack Handshake ---
    [[nodiscard]] godot::StringName get_plugin_domain_name() const {
        return godot::StringName("IdeamGeometry");
    }
    void register_task_domain_pack();

    [[nodiscard]] bool is_splines_handshake_available() const { return is_plugin_active("IdeamSplines"); }
    [[nodiscard]] bool is_tiles_handshake_available() const { return is_plugin_active("IdeamTiles"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }
    [[nodiscard]] bool is_cymatics_handshake_available() const { return is_plugin_active("IdeamCymatics"); }

    // --- Static Undo/Redo Bridge ---
    static godot::EditorUndoRedoManager *get_static_undo_redo();
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
