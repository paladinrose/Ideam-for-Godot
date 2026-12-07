#ifdef TOOLS_ENABLED

#include "godot/memory/memory_graph_inspector.h"
#include "godot/memory/ideam_memory_plugin.h"
#include "godot/memory/memory_graph_resource.h"

#include <godot_cpp/core/class_db.hpp>

using namespace godot;

namespace ideam::godot_ext {

void MemoryGraphInspector::_bind_methods() {}

EditorUndoRedoManager* MemoryGraphInspector::get_undo_redo() const {
    if (EditorUndoRedoManager* plugin_ur = IdeamMemoryPlugin::undo_redo()) {
        return plugin_ur;
    }
    return IdeamEditorInspectorPlugin::get_undo_redo();
}

bool MemoryGraphInspector::_can_handle(Object* p_object) const {
    if (!p_object) {
        return false;
    }
    return Object::cast_to<MemoryGraphResource>(p_object) != nullptr;
}

bool MemoryGraphInspector::_parse_property(
        Object* p_object,
        Variant::Type p_type,
        const String& p_name,
        PropertyHint p_hint_type,
        const String& p_hint_string,
        BitField<PropertyUsageFlags> p_usage_flags,
        bool p_wide) {
    (void)p_object;
    (void)p_type;
    (void)p_name;
    (void)p_hint_type;
    (void)p_hint_string;
    (void)p_usage_flags;
    (void)p_wide;
    return false;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
