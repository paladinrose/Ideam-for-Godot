#include "sub_graph_task_resource.h"
#include "godot/utilities/ideam_resource_registry.h"
#include "task_graph_resource.h"
#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

SubGraphTaskResource::SubGraphTaskResource() = default; 
SubGraphTaskResource::~SubGraphTaskResource() = default;

void SubGraphTaskResource::_bind_methods() {
    // Grouping UI properties for hierarchical topology logic
    ADD_GROUP("Sub-Graph Constraints", "");

    IdeamResourceRegistry::register_property_link_type("SubGraphTaskResource", "child_graph", "TaskGraphResource");

    // Child Graph Reference (Cycle-Safe Link)
    godot::ClassDB::bind_method(godot::D_METHOD("set_child_graph_link", "link"), &SubGraphTaskResource::set_child_graph_link);
    godot::ClassDB::bind_method(godot::D_METHOD("get_child_graph_link"), &SubGraphTaskResource::get_child_graph_link);
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::OBJECT, "child_graph", godot::PROPERTY_HINT_RESOURCE_TYPE, "IdeamResourceLink"), "set_child_graph_link", "get_child_graph_link");

    godot::ClassDB::bind_method(godot::D_METHOD("set_child_graph", "graph"), &SubGraphTaskResource::set_child_graph);
    godot::ClassDB::bind_method(godot::D_METHOD("get_child_graph"), &SubGraphTaskResource::get_child_graph);

    // Memory Aliasing Mappings
    godot::ClassDB::bind_method(godot::D_METHOD("set_grant_mappings", "mappings"), &SubGraphTaskResource::set_grant_mappings);
    godot::ClassDB::bind_method(godot::D_METHOD("get_grant_mappings"), &SubGraphTaskResource::get_grant_mappings);
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::DICTIONARY, "grant_mappings"), "set_grant_mappings", "get_grant_mappings");
}

void SubGraphTaskResource::set_child_graph_link(const godot::Ref<IdeamResourceLink>& p_link) {
    if (p_link == child_graph_link) return;
    child_graph_link = p_link;
    if (child_graph_link.is_valid() && godot::String(child_graph_link->get_expected_class()).is_empty()) {
        child_graph_link->set_expected_class("TaskGraphResource");
    }
    emit_changed();
}
godot::Ref<IdeamResourceLink> SubGraphTaskResource::get_child_graph_link() const { return child_graph_link; }

void SubGraphTaskResource::set_child_graph(const godot::Ref<TaskGraphResource>& p_graph) {
    if (p_graph.is_valid()) {
        child_graph_link = IdeamResourceLink::from_resource(p_graph, "TaskGraphResource");
    } else {
        child_graph_link.unref();
    }
    emit_changed();
}
godot::Ref<TaskGraphResource> SubGraphTaskResource::get_child_graph() const {
    return child_graph_link.is_valid() ? child_graph_link->resolve_as<TaskGraphResource>() : godot::Ref<TaskGraphResource>();
}

void SubGraphTaskResource::set_grant_mappings(const godot::Dictionary& p_mappings) {
    if (p_mappings == grant_mappings) return;
    grant_mappings = p_mappings;
    emit_changed();
}
godot::Dictionary SubGraphTaskResource::get_grant_mappings() const { return grant_mappings; }

} // namespace ideam::godot_ext