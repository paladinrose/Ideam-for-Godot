#ifdef TOOLS_ENABLED

#include "godot/graphs/ideam_graph_inspector.h"
#include "godot/graphs/ideam_graph_resource.h"
#include "godot/graphs/ideam_graphs_plugin.h"

#include <godot_cpp/core/class_db.hpp>

using namespace godot;

namespace ideam::godot_ext {

void IdeamGraphInspector::_bind_methods() {}

EditorUndoRedoManager* IdeamGraphInspector::get_undo_redo() const {
    if (EditorUndoRedoManager* plugin_ur = IdeamGraphsPlugin::undo_redo()) {
        return plugin_ur;
    }
    return IdeamEditorInspectorPlugin::get_undo_redo();
}

bool IdeamGraphInspector::_can_handle(Object* p_object) const {
    if (!p_object) {
        return false;
    }
    return Object::cast_to<IdeamGraphResource>(p_object) != nullptr;
}

bool IdeamGraphInspector::_parse_property(
        Object* /*p_object*/,
        Variant::Type /*p_type*/,
        const String& /*p_name*/,
        PropertyHint /*p_hint_type*/,
        const String& /*p_hint_string*/,
        BitField<PropertyUsageFlags> /*p_usage_flags*/,
        bool /*p_wide*/) {
    return false;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
