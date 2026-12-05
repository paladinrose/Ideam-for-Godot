#include "godot/controls/controls_registration.h"

#include "godot/controls/3d/control_3d.h"
#include "godot/controls/3d/control_3d_pool.h"
#include "godot/controls/3d/control_3d_theme.h"
#include "godot/controls/3d/labeller_3d.h"
#include "godot/controls/3d/spatial_pointer_3d.h"
#include "godot/controls/3d/ui_atlas_subviewport.h"
#include "godot/controls/circular_gauge.h"
#include "godot/controls/heatmap_grid.h"
#include "godot/controls/runtime_inspector.h"
#include "godot/controls/runtime_resource_picker.h"
#include "godot/controls/selection_list.h"
#include "godot/controls/style_3d_resource.h"
#include "godot/controls/theme_registry.h"
#include "godot/controls/theme_selector.h"

namespace ideam::godot_ext {

void register_controls_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        // 2D Controls & Theme Selection
        GDREGISTER_CLASS(CircularGauge);
        GDREGISTER_CLASS(HeatmapGrid);
        GDREGISTER_CLASS(SelectionList);
        GDREGISTER_CLASS(RuntimeResourcePicker);
        GDREGISTER_CLASS(RuntimeInspector);
        GDREGISTER_CLASS(ThemeRegistry);
        GDREGISTER_CLASS(ThemeSelector);

        // Base 3D Cascade Styling Interface
        GDREGISTER_CLASS(Style3DResource);
        GDREGISTER_CLASS(Theme3DResource);

        // 3D Diegetic Controls & Spatial UI
        GDREGISTER_CLASS(Control3DTheme);
        GDREGISTER_CLASS(UIAtlasSubViewport);
        GDREGISTER_CLASS(Control3D);
        GDREGISTER_CLASS(Control3DPool);
        GDREGISTER_CLASS(Labeller3D);
        GDREGISTER_CLASS(SpatialPointer3D);
    }
}

void unregister_controls_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        Theme3DResource::register_semantic_tag_extractor(nullptr);
    }
}

} // namespace ideam::godot_ext
