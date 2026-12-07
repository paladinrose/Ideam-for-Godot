#include "godot/tiles/tiles_registration.h"

#include "godot/tiles/composite_tiling_resource.h"
#include "godot/tiles/hyperbolic_poincare_tiling_resource.h"
#include "godot/tiles/spherical_goldberg_polyhedron_resource.h"
#include "godot/tiles/tile_region_2d_projector_3d.h"
#include "godot/tiles/tiles_task_registration.h"
#include "godot/tiles/tiling_region_node_2d.h"
#include "godot/tiles/tiling_resource.h"
#include "godot/tiles/tiling_surface_node_3d.h"
#include "godot/tiles/wallpaper_tiling_resource.h"
#include "godot/tiles/ui/composite_tiling_control.h"
#include "godot/tiles/ui/tile_fundamental_domain_canvas.h"
#include "godot/tiles/ui/tiling_region_preview_canvas.h"
#include "godot/tiles/ui/wallpaper_group_selector_control.h"
#include "godot/tiles/ui/wallpaper_tiling_control.h"

#ifdef TOOLS_ENABLED
#include "godot/tiles/editor/composite_tiling_resource_inspector.h"
#include "godot/tiles/editor/tiling_editor_inspector_base.h"
#include "godot/tiles/editor/wallpaper_tiling_resource_inspector.h"
#include "godot/tiles/ideam_tiles_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_tiles_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        // --- Tiling Resources (5; abstract base before concrete) ---
        GDREGISTER_ABSTRACT_CLASS(TilingResource);
        GDREGISTER_CLASS(WallpaperTilingResource);
        GDREGISTER_CLASS(CompositeTilingResource);
        GDREGISTER_CLASS(HyperbolicPoincareTilingResource);
        GDREGISTER_CLASS(SphericalGoldbergPolyhedronResource);

        // --- SceneTree Nodes & Trans-Environment 3D Gizmo (5) ---
        GDREGISTER_CLASS(TilingRegionNode2D);
        GDREGISTER_CLASS(TileRegion2DProjector3D);
        GDREGISTER_CLASS(TilingSurfaceNode3D);
        GDREGISTER_CLASS(GeodesicPlanetNode3D);
        GDREGISTER_CLASS(GeodesicPlanetGizmo);

        // --- Runtime Authoring Canvases & Controls (9) ---
        GDREGISTER_CLASS(TileFundamentalDomainCanvas);
        GDREGISTER_CLASS(TilingRegionPreviewCanvas);
        GDREGISTER_CLASS(PoincareDiskTilingCanvas);
        GDREGISTER_CLASS(SphericalGoldbergPreviewCanvas);
        GDREGISTER_CLASS(WallpaperGroupSelectorControl);
        GDREGISTER_CLASS(WallpaperTilingControl);
        GDREGISTER_CLASS(CompositeTilingControl);
        GDREGISTER_CLASS(HyperbolicPoincareTilingControl);
        GDREGISTER_CLASS(SphericalGoldbergControl);

        // --- ADR 0003 Tiles DOD Task Domain (9 tasks) ---
        register_tiles_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(TilingEditorInspectorBase);
        GDREGISTER_CLASS(WallpaperTilingResourceInspector);
        GDREGISTER_CLASS(CompositeTilingResourceInspector);
        GDREGISTER_CLASS(HyperbolicPoincareTilingResourceInspector);
        GDREGISTER_CLASS(SphericalGoldbergResourceInspector);
        GDREGISTER_CLASS(IdeamTilesPlugin);
    }
#endif
}

void unregister_tiles_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_tiles_task_domain();
    }
}

} // namespace ideam::godot_ext
