/**
 * @file register_types.cpp
 * @brief Unified GDExtension entry point dispatching Ideam's 6 tiered packs in topological DAG order.
 *
 * Godot 4.7 does not support cross-GDExtension GDCLASS inheritance (core/extension/gdextension.cpp)
 * and statically links godot-cpp per shared library. Linking the 6 compiler-isolated packs into one
 * GDExtension binary preserves all cross-pack GDCLASS hierarchies, single MemoryManagerDOD arena
 * ownership, and selective `packs=...` builds.
 */

#include <gdextension_interface.h>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

#ifdef IDEAM_PACK_IDEAM_FOUNDATION
#include "ideam_foundation/register_types.h"
#endif
#ifdef IDEAM_PACK_IDEAM_SPATIAL
#include "ideam_spatial/register_types.h"
#endif
#ifdef IDEAM_PACK_IDEAM_PRESENTATION
#include "ideam_presentation/register_types.h"
#endif
#ifdef IDEAM_PACK_IDEAM_RUNTIME_SIM
#include "ideam_runtime_sim/register_types.h"
#endif
#ifdef IDEAM_PACK_IDEAM_WORLDGEN
#include "ideam_worldgen/register_types.h"
#endif
#ifdef IDEAM_PACK_IDEAM_NARRATIVE_AI
#include "ideam_narrative_ai/register_types.h"
#endif

namespace {

void initialize_ideam_unified_module(godot::ModuleInitializationLevel p_level) {
    // Tier 0
#ifdef IDEAM_PACK_IDEAM_FOUNDATION
    initialize_ideam_foundation_module(p_level);
#endif
    // Tier 1
#ifdef IDEAM_PACK_IDEAM_SPATIAL
    initialize_ideam_spatial_module(p_level);
#endif
    // Tier 2
#ifdef IDEAM_PACK_IDEAM_PRESENTATION
    initialize_ideam_presentation_module(p_level);
#endif
#ifdef IDEAM_PACK_IDEAM_RUNTIME_SIM
    initialize_ideam_runtime_sim_module(p_level);
#endif
#ifdef IDEAM_PACK_IDEAM_WORLDGEN
    initialize_ideam_worldgen_module(p_level);
#endif
    // Tier 3
#ifdef IDEAM_PACK_IDEAM_NARRATIVE_AI
    initialize_ideam_narrative_ai_module(p_level);
#endif
}

void uninitialize_ideam_unified_module(godot::ModuleInitializationLevel p_level) {
    // Reverse topological teardown: Tier 3 -> Tier 2 -> Tier 1 -> Tier 0
#ifdef IDEAM_PACK_IDEAM_NARRATIVE_AI
    uninitialize_ideam_narrative_ai_module(p_level);
#endif
#ifdef IDEAM_PACK_IDEAM_WORLDGEN
    uninitialize_ideam_worldgen_module(p_level);
#endif
#ifdef IDEAM_PACK_IDEAM_RUNTIME_SIM
    uninitialize_ideam_runtime_sim_module(p_level);
#endif
#ifdef IDEAM_PACK_IDEAM_PRESENTATION
    uninitialize_ideam_presentation_module(p_level);
#endif
#ifdef IDEAM_PACK_IDEAM_SPATIAL
    uninitialize_ideam_spatial_module(p_level);
#endif
#ifdef IDEAM_PACK_IDEAM_FOUNDATION
    uninitialize_ideam_foundation_module(p_level);
#endif
}

} // namespace

extern "C" {

GDExtensionBool GDE_EXPORT ideam_library_init(
        GDExtensionInterfaceGetProcAddress p_get_proc_address,
        const GDExtensionClassLibraryPtr p_library,
        GDExtensionInitialization *r_initialization) {
    godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

    init_obj.register_initializer(initialize_ideam_unified_module);
    init_obj.register_terminator(uninitialize_ideam_unified_module);
    init_obj.set_minimum_library_initialization_level(godot::MODULE_INITIALIZATION_LEVEL_SCENE);

    return init_obj.init();
}

} // extern "C"
