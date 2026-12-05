#include "godot/controls/controls_registration.h"

#include "godot/controls/circular_gauge.h"
#include "godot/controls/heatmap_grid.h"
#include "godot/controls/runtime_inspector.h"
#include "godot/controls/runtime_resource_picker.h"
#include "godot/controls/selection_list.h"

namespace ideam::godot_ext {

void register_controls_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(CircularGauge);
        GDREGISTER_CLASS(HeatmapGrid);
        GDREGISTER_CLASS(SelectionList);
        GDREGISTER_CLASS(RuntimeResourcePicker);
        GDREGISTER_CLASS(RuntimeInspector);
    }
}

void unregister_controls_types(godot::ModuleInitializationLevel p_level) {
    (void)p_level;
}

} // namespace ideam::godot_ext
