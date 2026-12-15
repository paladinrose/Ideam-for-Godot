#include "register_types.h"

#include "godot/climatology/climatology_registration.h"
#include "godot/cymatics/cymatics_registration.h"
#include "godot/ecology/ecology_registration.h"
#include "godot/geomorphology/geomorphology_registration.h"
#include "godot/procedural_generation/procedural_generation_registration.h"
#include "godot/quantum_darwinism/quantum_darwinism_registration.h"
#include "godot/wave_function_collapse/wfc_registration.h"
#include "godot/world_streaming/world_streaming_registration.h"

#include <gdextension_interface.h>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

void initialize_ideam_worldgen_module(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ideam::godot_ext::register_procedural_generation_types(p_level);
        ideam::godot_ext::register_wfc_types(p_level);
        ideam::godot_ext::register_geomorphology_types(p_level);
        ideam::godot_ext::register_climatology_types(p_level);
        ideam::godot_ext::register_ecology_types(p_level);
        ideam::godot_ext::register_cymatics_types(p_level);
        ideam::godot_ext::register_quantum_darwinism_types(p_level);
        ideam::godot_ext::register_world_streaming_types(p_level);
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        ideam::godot_ext::register_procedural_generation_types(p_level);
        ideam::godot_ext::register_wfc_types(p_level);
        ideam::godot_ext::register_geomorphology_types(p_level);
        ideam::godot_ext::register_climatology_types(p_level);
        ideam::godot_ext::register_ecology_types(p_level);
        ideam::godot_ext::register_cymatics_types(p_level);
        ideam::godot_ext::register_quantum_darwinism_types(p_level);
        ideam::godot_ext::register_world_streaming_types(p_level);
    }
#endif
}

void uninitialize_ideam_worldgen_module(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ideam::godot_ext::unregister_world_streaming_types(p_level);
        ideam::godot_ext::unregister_quantum_darwinism_types(p_level);
        ideam::godot_ext::unregister_cymatics_types(p_level);
        ideam::godot_ext::unregister_ecology_types(p_level);
        ideam::godot_ext::unregister_climatology_types(p_level);
        ideam::godot_ext::unregister_geomorphology_types(p_level);
        ideam::godot_ext::unregister_wfc_types(p_level);
        ideam::godot_ext::unregister_procedural_generation_types(p_level);
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        ideam::godot_ext::unregister_world_streaming_types(p_level);
        ideam::godot_ext::unregister_quantum_darwinism_types(p_level);
        ideam::godot_ext::unregister_cymatics_types(p_level);
        ideam::godot_ext::unregister_ecology_types(p_level);
        ideam::godot_ext::unregister_climatology_types(p_level);
        ideam::godot_ext::unregister_geomorphology_types(p_level);
        ideam::godot_ext::unregister_wfc_types(p_level);
        ideam::godot_ext::unregister_procedural_generation_types(p_level);
    }
#endif
}

#ifndef IDEAM_UNIFIED_BUILD
extern "C" {
GDExtensionBool GDE_EXPORT ideam_worldgen_library_init(
        GDExtensionInterfaceGetProcAddress p_get_proc_address,
        const GDExtensionClassLibraryPtr p_library,
        GDExtensionInitialization *r_initialization) {
    godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

    init_obj.register_initializer(initialize_ideam_worldgen_module);
    init_obj.register_terminator(uninitialize_ideam_worldgen_module);
    init_obj.set_minimum_library_initialization_level(godot::MODULE_INITIALIZATION_LEVEL_SCENE);

    return init_obj.init();
}
}
#endif
