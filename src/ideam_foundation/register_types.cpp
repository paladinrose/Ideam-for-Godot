#include "register_types.h"

#include "godot/controls/controls_registration.h"
#include "godot/editor/editor_registration.h"
#include "godot/gizmos/gizmos_registration.h"
#include "godot/graphs/graphs_registration.h"
#include "godot/memory/memory_registration.h"
#include "godot/primitives/primitives_registration.h"
#include "godot/project_tools/project_tools_registration.h"
#include "godot/tasks/tasks_registration.h"
#include "godot/tools/tools_registration.h"
#include "godot/tutorials/tutorials_registration.h"
#include "godot/utilities/utilities_registration.h"
#include "godot/vr/vr_registration.h"

#include <gdextension_interface.h>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

void initialize_ideam_foundation_module(godot::ModuleInitializationLevel p_level) {
    // Dispatch per-domain registration units in topological order.
    ideam::godot_ext::register_utilities_types(p_level);
    ideam::godot_ext::register_editor_types(p_level);
    ideam::godot_ext::register_graphs_types(p_level);
    ideam::godot_ext::register_memory_types(p_level);
    ideam::godot_ext::register_tasks_types(p_level);
    ideam::godot_ext::register_controls_types(p_level);
    ideam::godot_ext::register_tools_types(p_level);
    ideam::godot_ext::register_primitives_types(p_level);
    ideam::godot_ext::register_gizmos_types(p_level);
    ideam::godot_ext::register_project_tools_types(p_level);
    ideam::godot_ext::register_vr_types(p_level);
    ideam::godot_ext::register_tutorials_types(p_level);
}

void uninitialize_ideam_foundation_module(godot::ModuleInitializationLevel p_level) {
    // Tear down in reverse topological order.
    ideam::godot_ext::unregister_tutorials_types(p_level);
    ideam::godot_ext::unregister_vr_types(p_level);
    ideam::godot_ext::unregister_project_tools_types(p_level);
    ideam::godot_ext::unregister_gizmos_types(p_level);
    ideam::godot_ext::unregister_primitives_types(p_level);
    ideam::godot_ext::unregister_tools_types(p_level);
    ideam::godot_ext::unregister_controls_types(p_level);
    ideam::godot_ext::unregister_tasks_types(p_level);
    ideam::godot_ext::unregister_memory_types(p_level);
    ideam::godot_ext::unregister_graphs_types(p_level);
    ideam::godot_ext::unregister_editor_types(p_level);
    ideam::godot_ext::unregister_utilities_types(p_level);
}

#ifndef IDEAM_UNIFIED_BUILD
extern "C" {
GDExtensionBool GDE_EXPORT ideam_foundation_library_init(
        GDExtensionInterfaceGetProcAddress p_get_proc_address,
        const GDExtensionClassLibraryPtr p_library,
        GDExtensionInitialization *r_initialization) {
    godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

    init_obj.register_initializer(initialize_ideam_foundation_module);
    init_obj.register_terminator(uninitialize_ideam_foundation_module);
    init_obj.set_minimum_library_initialization_level(godot::MODULE_INITIALIZATION_LEVEL_SCENE);

    return init_obj.init();
}
}
#endif
