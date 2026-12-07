#include "godot/images/images_registration.h"

#include "godot/images/image_buffer_bridge.h"
#include "godot/images/images_task_registration.h"

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_images_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(ImageBufferBridge);
        register_images_task_domain();
    }
}

void unregister_images_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_images_task_domain();
    }
}

} // namespace ideam::godot_ext
