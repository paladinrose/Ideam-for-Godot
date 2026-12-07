#include "godot/animation/animation_registration.h"

#include "godot/animation/animation_rig_bridge.h"
#include "godot/animation/animation_task_registration.h"

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_animation_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(AnimationRigBridge);
        register_animation_task_domain();
    }
}

void unregister_animation_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_animation_task_domain();
    }
}

} // namespace ideam::godot_ext
