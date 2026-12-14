#include "godot/navigation/navigation_registration.h"

#include "godot/navigation/data_oriented_navigation.h"
#include "godot/navigation/navigation_flow_field_resource.h"
#include "godot/navigation/navigation_influence_map_resource.h"
#include "godot/navigation/navigation_sim_bridge.h"
#include "godot/navigation/navigation_task_registration.h"

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_navigation_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(NavigationFlowFieldResource);
        GDREGISTER_CLASS(NavigationInfluenceMapResource);
        GDREGISTER_CLASS(NavigationSimBridge);
        GDREGISTER_CLASS(DataOrientedNavigation);
        register_navigation_task_domain();
    }
}

void unregister_navigation_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_navigation_task_domain();
    }
}

} // namespace ideam::godot_ext
