#include "godot/graphs/graphs_registration.h"

#include "godot/graphs/ideam_graph_group_resource.h"
#include "godot/graphs/ideam_graph_node_resource.h"
#include "godot/graphs/ideam_graph_resource.h"

namespace ideam::godot_ext {

void register_graphs_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(IdeamGraphNodeResource);
        GDREGISTER_CLASS(IdeamGraphGroupResource);
        GDREGISTER_CLASS(IdeamGraphResource);
    }
}

void unregister_graphs_types(godot::ModuleInitializationLevel /*p_level*/) {}

} // namespace ideam::godot_ext
