#include "register_types.h"

#include "godot/audio/audio_registration.h"
#include "godot/cinematography/cinematography_registration.h"
#include "godot/lighting/lighting_registration.h"
#include "godot/materials/materials_registration.h"
#include "godot/vfx/vfx_registration.h"

#include <gdextension_interface.h>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

void initialize_ideam_presentation_module(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ideam::godot_ext::register_materials_types(p_level);
        ideam::godot_ext::register_lighting_types(p_level);
        ideam::godot_ext::register_cinematography_types(p_level);
        ideam::godot_ext::register_vfx_types(p_level);
        ideam::godot_ext::register_audio_types(p_level);
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        ideam::godot_ext::register_materials_types(p_level);
        ideam::godot_ext::register_lighting_types(p_level);
        ideam::godot_ext::register_cinematography_types(p_level);
        ideam::godot_ext::register_vfx_types(p_level);
        ideam::godot_ext::register_audio_types(p_level);
    }
#endif
}

void uninitialize_ideam_presentation_module(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ideam::godot_ext::unregister_audio_types(p_level);
        ideam::godot_ext::unregister_vfx_types(p_level);
        ideam::godot_ext::unregister_cinematography_types(p_level);
        ideam::godot_ext::unregister_lighting_types(p_level);
        ideam::godot_ext::unregister_materials_types(p_level);
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        ideam::godot_ext::unregister_audio_types(p_level);
        ideam::godot_ext::unregister_vfx_types(p_level);
        ideam::godot_ext::unregister_cinematography_types(p_level);
        ideam::godot_ext::unregister_lighting_types(p_level);
        ideam::godot_ext::unregister_materials_types(p_level);
    }
#endif
}

#ifndef IDEAM_UNIFIED_BUILD
extern "C" {
GDExtensionBool GDE_EXPORT ideam_presentation_library_init(
        GDExtensionInterfaceGetProcAddress p_get_proc_address,
        const GDExtensionClassLibraryPtr p_library,
        GDExtensionInitialization *r_initialization) {
    godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

    init_obj.register_initializer(initialize_ideam_presentation_module);
    init_obj.register_terminator(uninitialize_ideam_presentation_module);
    init_obj.set_minimum_library_initialization_level(godot::MODULE_INITIALIZATION_LEVEL_SCENE);

    return init_obj.init();
}
}
#endif
