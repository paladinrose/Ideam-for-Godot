#include "register_types.h"

#include "godot/games/games_registration.h"
#include "godot/navigation/navigation_registration.h"
#include "godot/networking/networking_registration.h"
#include "godot/physics/physics_registration.h"

#include <gdextension_interface.h>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

void initialize_ideam_runtime_sim_module(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ideam::godot_ext::register_physics_types(p_level);
        ideam::godot_ext::register_navigation_types(p_level);
        ideam::godot_ext::register_networking_types(p_level);
        ideam::godot_ext::register_games_types(p_level);
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        ideam::godot_ext::register_physics_types(p_level);
        ideam::godot_ext::register_navigation_types(p_level);
        ideam::godot_ext::register_networking_types(p_level);
        ideam::godot_ext::register_games_types(p_level);
    }
#endif
}

void uninitialize_ideam_runtime_sim_module(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ideam::godot_ext::unregister_games_types(p_level);
        ideam::godot_ext::unregister_networking_types(p_level);
        ideam::godot_ext::unregister_navigation_types(p_level);
        ideam::godot_ext::unregister_physics_types(p_level);
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        ideam::godot_ext::unregister_games_types(p_level);
        ideam::godot_ext::unregister_networking_types(p_level);
        ideam::godot_ext::unregister_navigation_types(p_level);
        ideam::godot_ext::unregister_physics_types(p_level);
    }
#endif
}

#ifndef IDEAM_UNIFIED_BUILD
extern "C" {
GDExtensionBool GDE_EXPORT ideam_runtime_sim_library_init(
        GDExtensionInterfaceGetProcAddress p_get_proc_address,
        const GDExtensionClassLibraryPtr p_library,
        GDExtensionInitialization *r_initialization) {
    godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

    init_obj.register_initializer(initialize_ideam_runtime_sim_module);
    init_obj.register_terminator(uninitialize_ideam_runtime_sim_module);
    init_obj.set_minimum_library_initialization_level(godot::MODULE_INITIALIZATION_LEVEL_SCENE);

    return init_obj.init();
}
}
#endif
