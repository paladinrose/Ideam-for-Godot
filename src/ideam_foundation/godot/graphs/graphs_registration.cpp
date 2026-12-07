#include "godot/graphs/graphs_registration.h"

#include "godot/graphs/ideam_graph_group_resource.h"
#include "godot/graphs/ideam_graph_node_resource.h"
#include "godot/graphs/ideam_graph_resource.h"

#ifdef TOOLS_ENABLED
#include "godot/graphs/graph_composer.h"
#include "godot/graphs/ideam_graph_edit.h"
#include "godot/graphs/ideam_graph_inspector.h"
#include "godot/graphs/ideam_graph_node.h"
#include "godot/graphs/ideam_graphs_plugin.h"
#endif

namespace ideam::godot_ext {

void register_graphs_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(IdeamGraphNodeResource);
        GDREGISTER_CLASS(IdeamGraphGroupResource);
        GDREGISTER_CLASS(IdeamGraphResource);
    }
#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(IdeamGraphNode);
        GDREGISTER_CLASS(IdeamGraphEdit);
        GDREGISTER_CLASS(GraphComposer);
        GDREGISTER_CLASS(IdeamGraphInspector);
        GDREGISTER_CLASS(IdeamGraphsPlugin);
    }
#endif
}

void unregister_graphs_types(godot::ModuleInitializationLevel /*p_level*/) {}

} // namespace ideam::godot_ext
