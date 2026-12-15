#include "register_types.h"

#include "godot/linguistics/linguistics_registration.h"
#include "godot/minds/minds_registration.h"
#include "godot/narratives/narratives_registration.h"
#include "godot/communications/communications_registration.h"

#include <gdextension_interface.h>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

void initialize_ideam_narrative_ai_module(godot::ModuleInitializationLevel p_level) {
    ideam::godot_ext::register_linguistics_types(p_level);
    ideam::godot_ext::register_minds_types(p_level);
    ideam::godot_ext::register_narratives_types(p_level);
    ideam::godot_ext::register_communications_types(p_level);
}

void uninitialize_ideam_narrative_ai_module(godot::ModuleInitializationLevel p_level) {
    ideam::godot_ext::unregister_communications_types(p_level);
    ideam::godot_ext::unregister_narratives_types(p_level);
    ideam::godot_ext::unregister_minds_types(p_level);
    ideam::godot_ext::unregister_linguistics_types(p_level);
}

#ifndef IDEAM_UNIFIED_BUILD
extern "C" {
GDExtensionBool GDE_EXPORT ideam_narrative_ai_library_init(
        GDExtensionInterfaceGetProcAddress p_get_proc_address,
        const GDExtensionClassLibraryPtr p_library,
        GDExtensionInitialization *r_initialization) {
    godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

    init_obj.register_initializer(initialize_ideam_narrative_ai_module);
    init_obj.register_terminator(uninitialize_ideam_narrative_ai_module);
    init_obj.set_minimum_library_initialization_level(godot::MODULE_INITIALIZATION_LEVEL_SCENE);

    return init_obj.init();
}
}
#endif
