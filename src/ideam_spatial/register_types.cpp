#include "register_types.h"

#include "godot/animation/animation_registration.h"
#include "godot/characters/characters_registration.h"
#include "godot/design/design_registration.h"
#include "godot/geometry/geometry_registration.h"
#include "godot/images/images_registration.h"
#include "godot/mesh/mesh_registration.h"
#include "godot/splines/splines_registration.h"
#include "godot/surfaces/surfaces_registration.h"
#include "godot/tiles/tiles_registration.h"

#include <gdextension_interface.h>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

void initialize_ideam_spatial_module(godot::ModuleInitializationLevel p_level) {
    ideam::godot_ext::register_mesh_types(p_level);
    ideam::godot_ext::register_geometry_types(p_level);
    ideam::godot_ext::register_splines_types(p_level);
    ideam::godot_ext::register_surfaces_types(p_level);
    ideam::godot_ext::register_tiles_types(p_level);
    ideam::godot_ext::register_images_types(p_level);
    ideam::godot_ext::register_animation_types(p_level);
    ideam::godot_ext::register_design_types(p_level);
    ideam::godot_ext::register_characters_types(p_level);
}

void uninitialize_ideam_spatial_module(godot::ModuleInitializationLevel p_level) {
    ideam::godot_ext::unregister_characters_types(p_level);
    ideam::godot_ext::unregister_design_types(p_level);
    ideam::godot_ext::unregister_animation_types(p_level);
    ideam::godot_ext::unregister_images_types(p_level);
    ideam::godot_ext::unregister_tiles_types(p_level);
    ideam::godot_ext::unregister_surfaces_types(p_level);
    ideam::godot_ext::unregister_splines_types(p_level);
    ideam::godot_ext::unregister_geometry_types(p_level);
    ideam::godot_ext::unregister_mesh_types(p_level);
}

#ifndef IDEAM_UNIFIED_BUILD
extern "C" {
GDExtensionBool GDE_EXPORT ideam_spatial_library_init(
        GDExtensionInterfaceGetProcAddress p_get_proc_address,
        const GDExtensionClassLibraryPtr p_library,
        GDExtensionInitialization *r_initialization) {
    godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

    init_obj.register_initializer(initialize_ideam_spatial_module);
    init_obj.register_terminator(uninitialize_ideam_spatial_module);
    init_obj.set_minimum_library_initialization_level(godot::MODULE_INITIALIZATION_LEVEL_SCENE);

    return init_obj.init();
}
}
#endif
