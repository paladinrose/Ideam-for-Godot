#include "godot/memory/memory_registration.h"

#include "godot/memory/grant_part_resource.h"
#include "godot/memory/managed_buffer_resource.h"
#include "godot/memory/memory_buffer_resource.h"
#include "godot/memory/memory_buffer_selection_resource.h"
#include "godot/memory/memory_grant_resource.h"
#include "godot/memory/memory_graph_node_resource.h"
#include "godot/memory/memory_graph_resource.h"
#include "godot/memory/memory_manager_resource.h"

namespace ideam::godot_ext {

void register_memory_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(MemoryBufferSelectionResource);
        GDREGISTER_CLASS(MemoryBufferResource);
        GDREGISTER_CLASS(ManagedBufferResource);
        GDREGISTER_CLASS(GrantPartResource);
        GDREGISTER_CLASS(MemoryGrantResource);
        GDREGISTER_CLASS(MemoryManagerResource);
        GDREGISTER_CLASS(MemoryGraphNodeResource);
        GDREGISTER_CLASS(MemoryGraphResource);
    }
}

void unregister_memory_types(godot::ModuleInitializationLevel /*p_level*/) {}

} // namespace ideam::godot_ext
