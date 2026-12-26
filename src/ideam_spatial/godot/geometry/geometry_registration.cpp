#include "godot/geometry/geometry_registration.h"

#include "godot/geometry/csg_polygon_node_2d.h"
#include "godot/geometry/geometry_2d_projector_3d.h"
#include "godot/geometry/geometry_projector_gizmo.h"
#include "godot/geometry/geometry_resource.h"
#include "godot/geometry/geometry_task_registration.h"
#include "godot/geometry/paged_vector_tile_cache_bridge.h"
#include "godot/geometry/resources/polygon_2d_resource.h"
#include "godot/geometry/resources/sdf_field_resource.h"
#include "godot/geometry/resources/sdf_grid_2d_resource.h"
#include "godot/geometry/resources/tensor_field_2d_resource.h"
#include "godot/geometry/resources/vector_graphic_resource.h"
#include "godot/geometry/resources/voronoi_diagram_2d_resource.h"
#include "godot/geometry/sdf_gpu_bridge.h"
#include "godot/geometry/sdf_volume_gizmo.h"
#include "godot/geometry/sdf_volume_node_3d.h"
#include "godot/geometry/ui/geometry_canvas_2d_base.h"
#include "godot/geometry/ui/geometry_composer.h"
#include "godot/geometry/ui/geometry_csg_bridge_control.h"
#include "godot/geometry/ui/paged_vector_tile_atlas_editor_control.h"
#include "godot/geometry/ui/polygon_2d_control.h"
#include "godot/geometry/ui/sdf_field_editor_control.h"
#include "godot/geometry/ui/sdf_grid_2d_canvas.h"
#include "godot/geometry/ui/tensor_field_2d_canvas.h"
#include "godot/geometry/ui/vector_graphic_editor_control.h"
#include "godot/geometry/ui/vector_icon_editor_control.h"
#include "godot/geometry/ui/voronoi_2d_canvas.h"

#ifdef TOOLS_ENABLED
#include "godot/geometry/editor/geometry_editor_inspector_base.h"
#include "godot/geometry/ideam_geometry_plugin.h"
#include "godot/geometry/ui/sdf_volume_viewport_toolbar.h"
#endif

namespace ideam::godot_ext {

void register_geometry_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(GeometryResource);
        GDREGISTER_CLASS(Polygon2DResource);
        GDREGISTER_CLASS(VoronoiDiagram2DResource);
        GDREGISTER_CLASS(SDFGrid2DResource);
        GDREGISTER_CLASS(SDFFieldResource);
        GDREGISTER_CLASS(VectorGraphicResource);
        GDREGISTER_CLASS(SDFGpuBridge);
        GDREGISTER_CLASS(SDFVolumeNode3D);
        GDREGISTER_CLASS(PagedVectorTileCache);
        GDREGISTER_CLASS(TensorField2DResource);

        GDREGISTER_CLASS(CSGPolygonNode2D);
        GDREGISTER_CLASS(Geometry2DProjector3D);
        GDREGISTER_CLASS(GeometryProjectorGizmo);
        GDREGISTER_CLASS(SDFVolumeGizmo);

        GDREGISTER_CLASS(GeometryCanvas2DBase);
        GDREGISTER_CLASS(Polygon2DCanvas);
        GDREGISTER_CLASS(GeometryCSGPreviewCanvas);
        GDREGISTER_CLASS(GeometryCSGBridgeControl);
        GDREGISTER_CLASS(Polygon2DControl);
        GDREGISTER_CLASS(Voronoi2DCanvas);
        GDREGISTER_CLASS(Voronoi2DControl);
        GDREGISTER_CLASS(SDFGrid2DCanvas);
        GDREGISTER_CLASS(SDFGrid2DControl);
        GDREGISTER_CLASS(TensorField2DCanvas);
        GDREGISTER_CLASS(TensorField2DControl);
        GDREGISTER_CLASS(SDFFieldEditorControl);
        GDREGISTER_CLASS(PagedVectorTileSlotGrid);
        GDREGISTER_CLASS(PagedVectorTileAtlasEditorControl);
        GDREGISTER_CLASS(VectorGraphicEditorControl);
        GDREGISTER_CLASS(VectorIconEditorControl);
        GDREGISTER_CLASS(GeometryComposer);

        register_geometry_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(GeometryEditorInspectorBase);
        GDREGISTER_CLASS(Polygon2DResourceInspector);
        GDREGISTER_CLASS(VoronoiDiagram2DResourceInspector);
        GDREGISTER_CLASS(SDFGrid2DResourceInspector);
        GDREGISTER_CLASS(TensorField2DResourceInspector);
        GDREGISTER_CLASS(SDFFieldResourceInspector);
        GDREGISTER_CLASS(SDFVolumeNode3DInspector);
        GDREGISTER_CLASS(VectorGraphicResourceInspector);
        GDREGISTER_CLASS(PagedVectorTileCacheInspector);
        GDREGISTER_CLASS(SDFVolumeViewportToolbar);
        GDREGISTER_CLASS(IdeamGeometryPlugin);
    }
#endif
}

void unregister_geometry_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_geometry_task_domain();
    }
}

} // namespace ideam::godot_ext
