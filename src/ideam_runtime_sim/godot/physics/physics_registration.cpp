#include "godot/physics/physics_registration.h"

#include "godot/physics/physics_sim_bridge.h"
#include "godot/physics/physics_task_registration.h"

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_physics_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(PhysicsSimBridge);
        register_physics_task_domain();
    }
}

void unregister_physics_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_physics_task_domain();
    }
}

} // namespace ideam::godot_ext
