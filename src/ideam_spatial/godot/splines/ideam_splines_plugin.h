#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file ideam_splines_plugin.h
 * @brief Editor plugin entry point for `ideam_spatial/godot/splines/`.
 *
 * Responsibilities:
 * - Manages the `"IdeamSplines"` active-plugin handshake in `res://.ideam_registry.cfg`.
 * - Registers the `"IdeamSplines"` `TaskDomainPack` with `IdeamTaskRegistry`.
 * - Publishes the neutral `IDEAM_EDITOR_UNDO_REDO_SERVICE_ID` hook in `ToolRegistry`.
 * - Registers all 5 spline resource inspectors (`Spline1DResourceInspector` ..
 *   `Spline4DResourceInspector`, `SplineTweenResourceInspector`), all 7 trans-environment
 *   3D/4D `IdeamGizmo` instances, the `Spline2DViewportEditor` canvas toolbar, the 3D
 *   `IdeamSpatialToolbar`, and `GeometryComposer` workspace controls.
 */

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/gizmos/ideam_spatial_toolbar.h"
#include "godot/splines/editor/spline_1d_resource_inspector.h"
#include "godot/splines/editor/spline_2d_resource_inspector.h"
#include "godot/splines/editor/spline_2d_viewport_editor.h"
#include "godot/splines/editor/spline_3d_resource_inspector.h"
#include "godot/splines/editor/spline_4d_resource_inspector.h"
#include "godot/splines/editor/spline_tween_resource_inspector.h"
#include "godot/splines/spline_3d/csg_spline_gizmo.h"
#include "godot/splines/spline_3d/spline_3d_gizmo.h"
#include "godot/splines/spline_3d/spline_cage_gizmo.h"
#include "godot/splines/spline_3d/spline_corridor_gizmo.h"
#include "godot/splines/spline_3d/spline_extrude_gizmo.h"
#include "godot/splines/spline_3d/spline_scatter_gizmo.h"
#include "godot/splines/spline_4d/spline_4d_gizmo.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>
#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Godot `EditorPlugin` managing IdeamSplines inspectors, gizmos, viewports, and domain tasks.
 */
class IDEAM_SPATIAL_API IdeamSplinesPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamSplinesPlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamSplinesPlugin *singleton;

    static constexpr std::string_view SPLINES_SETTINGS_PATH =
        "res://addons/ideam_spatial/resources/project_splines_settings.res";

    // Active Editor Inspector Plugins (1D - 4D + Multi-Track SplineTweener)
    godot::Ref<Spline1DResourceInspector> spline_1d_inspector;
    godot::Ref<Spline2DResourceInspector> spline_2d_inspector;
    godot::Ref<Spline3DResourceInspector> spline_3d_inspector;
    godot::Ref<Spline4DResourceInspector> spline_4d_inspector;
    godot::Ref<SplineTweenResourceInspector> spline_tween_inspector;

    // Active 3D Viewport Gizmos (3D, Cage, CSG, 4D, Extrude, Scatter & Corridor)
    godot::Ref<Spline3DGizmo> spline_3d_gizmo;
    godot::Ref<SplineCageGizmo> spline_cage_gizmo;
    godot::Ref<CSGSplineGizmo> csg_spline_gizmo;
    godot::Ref<Spline4DGizmo> spline_4d_gizmo;
    godot::Ref<SplineExtrudeGizmo> spline_extrude_gizmo;
    godot::Ref<SplineScatterGizmo> spline_scatter_gizmo;
    godot::Ref<SplineCorridorGizmo> spline_corridor_gizmo;

    // 2D Scene-Space Viewport Editor & Canvas Toolbar (SplineNode2D & SplinePolygon2D)
    Spline2DViewportEditor *spline_2d_viewport_editor = nullptr;

    // 3D Spatial Viewport Toolbar (Spline3DViewportEditor)
    IdeamSpatialToolbar *spline_3d_toolbar_ = nullptr;
    uint64_t selected_spatial_node_id_      = 0u;
    void _on_spline_3d_mode_changed(const godot::StringName &p_mode_id);

public:
    IdeamSplinesPlugin();
    ~IdeamSplinesPlugin() override;

    [[nodiscard]] static IdeamSplinesPlugin *get_singleton() noexcept { return singleton; }

    // --- EditorPlugin Lifecycle ---
    void _enter_tree() override;
    void _exit_tree() override;

    // --- 2D & 3D Scene-Space Viewport Editing Hooks ---
    bool _handles(godot::Object *p_object) const override;
    void _edit(godot::Object *p_object) override;
    void _make_visible(bool p_visible) override;
    bool _forward_canvas_gui_input(const godot::Ref<godot::InputEvent> &p_event) override;
    void _forward_canvas_draw_over_viewport(godot::Control *p_viewport_control) override;
    int32_t _forward_3d_gui_input(
        godot::Camera3D *p_viewport_camera,
        const godot::Ref<godot::InputEvent> &p_event
    ) override;

    // --- Cross-Plugin Ecosystem & TaskDomainPack Handshake ---
    [[nodiscard]] godot::StringName get_plugin_domain_name() const {
        return godot::StringName("IdeamSplines");
    }
    void register_task_domain_pack();

    [[nodiscard]] bool is_geometry_handshake_available() const { return is_plugin_active("IdeamGeometry"); }
    [[nodiscard]] bool is_tiles_handshake_available() const { return is_plugin_active("IdeamTiles"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }

    // --- Static Undo/Redo Bridge ---
    static godot::EditorUndoRedoManager *get_static_undo_redo();
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
