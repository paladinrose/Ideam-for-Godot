#include "godot/splines/splines_registration.h"

#include "godot/splines/spline_resource.h"
#include "godot/splines/splines_task_registration.h"
#include "godot/splines/spline_1d/spline_1d_control.h"
#include "godot/splines/spline_1d/spline_1d_resource.h"
#include "godot/splines/spline_1d/spline_node.h"
#include "godot/splines/spline_2d/spline_2d_control.h"
#include "godot/splines/spline_2d/spline_2d_projector_3d.h"
#include "godot/splines/spline_2d/spline_2d_resource.h"
#include "godot/splines/spline_2d/spline_node2d.h"
#include "godot/splines/spline_2d/spline_polygon_2d.h"
#include "godot/splines/spline_3d/csg_spline_gizmo.h"
#include "godot/splines/spline_3d/csg_spline_node_3d.h"
#include "godot/splines/spline_3d/spline_3d_control.h"
#include "godot/splines/spline_3d/spline_3d_gizmo.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/splines/spline_3d/spline_cage_gizmo.h"
#include "godot/splines/spline_3d/spline_cage_node_3d.h"
#include "godot/splines/spline_3d/spline_cage_volume_resource.h"
#include "godot/splines/spline_3d/spline_corridor_gizmo.h"
#include "godot/splines/spline_3d/spline_extrude_gizmo.h"
#include "godot/splines/spline_3d/spline_extrude_mesh_3d.h"
#include "godot/splines/spline_3d/spline_multi_mesh_3d.h"
#include "godot/splines/spline_3d/spline_node3d.h"
#include "godot/splines/spline_3d/spline_scatter_gizmo.h"
#include "godot/splines/spline_3d/spline_zone_3d.h"
#include "godot/splines/spline_4d/color_spline_control.h"
#include "godot/splines/spline_4d/spline_4d_control.h"
#include "godot/splines/spline_4d/spline_4d_gizmo.h"
#include "godot/splines/spline_4d/spline_4d_resource.h"
#include "godot/splines/spline_4d/spline_node4d.h"
#include "godot/splines/ui/spline_canvas_base.h"
#include "godot/splines/ui/spline_control_base.h"
#include "godot/splines/ui/spline_csg_bridge_control.h"
#include "godot/splines/ui/spline_envelope_slider.h"
#include "godot/splines/ui/spline_hitbox_button.h"
#include "godot/splines/ui/spline_path_container.h"
#include "godot/splines/ui/spline_point_field.h"
#include "godot/splines/ui/spline_section_field.h"
#include "godot/splines/ui/spline_tweener.h"
#include "godot/splines/ui/spline_tweener_control.h"

#ifdef TOOLS_ENABLED
#include "godot/splines/editor/spline_1d_resource_inspector.h"
#include "godot/splines/editor/spline_2d_resource_inspector.h"
#include "godot/splines/editor/spline_2d_viewport_editor.h"
#include "godot/splines/editor/spline_3d_resource_inspector.h"
#include "godot/splines/editor/spline_4d_resource_inspector.h"
#include "godot/splines/editor/spline_editor_inspector_base.h"
#include "godot/splines/editor/spline_tween_resource_inspector.h"
#include "godot/splines/ideam_splines_plugin.h"
#endif

namespace ideam::godot_ext {

void register_splines_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        // --- Resources (6) ---
        GDREGISTER_CLASS(SplineResource);
        GDREGISTER_CLASS(Spline1DResource);
        GDREGISTER_CLASS(Spline2DResource);
        GDREGISTER_CLASS(Spline3DResource);
        GDREGISTER_CLASS(SplineCageVolumeResource);
        GDREGISTER_CLASS(Spline4DResource);

        // --- SceneTree Nodes (11) ---
        GDREGISTER_CLASS(SplineNode);
        GDREGISTER_CLASS(SplineNode2D);
        GDREGISTER_CLASS(SplinePolygon2D);
        GDREGISTER_CLASS(Spline2DProjector3D);
        GDREGISTER_CLASS(SplineNode3D);
        GDREGISTER_CLASS(SplineCageNode3D);
        GDREGISTER_CLASS(CSGSplineNode3D);
        GDREGISTER_CLASS(SplineExtrudeMesh3D);
        GDREGISTER_CLASS(SplineMultiMesh3D);
        GDREGISTER_CLASS(SplineZone3D);
        GDREGISTER_CLASS(SplineNode4D);

        // --- Runtime UI & Tweening (7) ---
        GDREGISTER_CLASS(SplineEnvelopeSlider);
        GDREGISTER_CLASS(SplineHitboxButton);
        GDREGISTER_CLASS(SplineRegionControl);
        GDREGISTER_CLASS(SplinePathContainer);
        GDREGISTER_CLASS(SplineTweenTrack);
        GDREGISTER_CLASS(SplineTweenResource);
        GDREGISTER_CLASS(SplineTweener);

        // --- Trans-Environment 3D/4D IdeamGizmos (7) ---
        GDREGISTER_CLASS(Spline3DGizmo);
        GDREGISTER_CLASS(SplineCageGizmo);
        GDREGISTER_CLASS(CSGSplineGizmo);
        GDREGISTER_CLASS(Spline4DGizmo);
        GDREGISTER_CLASS(SplineExtrudeGizmo);
        GDREGISTER_CLASS(SplineScatterGizmo);
        GDREGISTER_CLASS(SplineCorridorGizmo);

        // --- Authoring UI Canvases, Fields & Controls (15; base classes before subclasses) ---
        GDREGISTER_CLASS(SplineCanvasBase);
        GDREGISTER_CLASS(SplinePointField);
        GDREGISTER_CLASS(SplineSectionField);
        GDREGISTER_CLASS(SplineControlBase);
        GDREGISTER_CLASS(Spline1DEqualizerCanvas);
        GDREGISTER_CLASS(Spline1DControl);
        GDREGISTER_CLASS(Spline2DCanvas);
        GDREGISTER_CLASS(Spline2DControl);
        GDREGISTER_CLASS(Spline3DControl);
        GDREGISTER_CLASS(Spline4DWChannelCanvas);
        GDREGISTER_CLASS(Spline4DControl);
        GDREGISTER_CLASS(ColorSplineWheelCanvas);
        GDREGISTER_CLASS(ColorSplineControl);
        GDREGISTER_CLASS(SplineCSGBridgeControl);
        GDREGISTER_CLASS(SplineTweenerControl);

        // --- ADR 0003 Splines DOD Task Domain (12 tasks) ---
        register_splines_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(SplineEditorInspectorBase);
        GDREGISTER_CLASS(Spline1DResourceInspector);
        GDREGISTER_CLASS(Spline2DResourceInspector);
        GDREGISTER_CLASS(Spline3DResourceInspector);
        GDREGISTER_CLASS(Spline4DResourceInspector);
        GDREGISTER_CLASS(SplineTweenResourceInspector);
        GDREGISTER_CLASS(Spline2DViewportEditor);
        GDREGISTER_CLASS(IdeamSplinesPlugin);
    }
#endif
}

void unregister_splines_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_splines_task_domain();
    }
}

} // namespace ideam::godot_ext
