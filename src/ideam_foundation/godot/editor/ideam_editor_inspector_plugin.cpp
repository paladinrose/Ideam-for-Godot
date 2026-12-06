#ifdef TOOLS_ENABLED

#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/core/class_db.hpp>

using namespace godot;

namespace ideam::godot_ext {

void IdeamEditorInspectorPlugin::_bind_methods() {
    ClassDB::bind_method(
            D_METHOD("set_tool_context", "context"),
            &IdeamEditorInspectorPlugin::set_tool_context);
    ClassDB::bind_method(D_METHOD("get_tool_context"), &IdeamEditorInspectorPlugin::get_tool_context);
    ClassDB::bind_method(
            D_METHOD("set_editor_undo_redo", "manager"),
            &IdeamEditorInspectorPlugin::set_editor_undo_redo);
    ClassDB::bind_method(D_METHOD("get_undo_redo"), &IdeamEditorInspectorPlugin::get_undo_redo);
    ClassDB::bind_method(
            D_METHOD("resolve_shared_undo_redo"),
            &IdeamEditorInspectorPlugin::resolve_shared_undo_redo);
}

void IdeamEditorInspectorPlugin::set_tool_context(const Ref<ToolContext> &p_context) {
    tool_context_ = p_context;
}

void IdeamEditorInspectorPlugin::set_editor_undo_redo(EditorUndoRedoManager *p_manager) {
    editor_undo_redo_ = p_manager;
}

Ref<IdeamUndoRedo> IdeamEditorInspectorPlugin::resolve_shared_undo_redo() const {
    if (tool_context_.is_valid() && tool_context_->get_undo_redo().is_valid()) {
        Ref<IdeamUndoRedo> shared_ur = tool_context_->get_undo_redo();
        if (EditorUndoRedoManager *editor_manager = get_undo_redo()) {
            if (!shared_ur->get_editor_undo_redo()) {
                shared_ur->set_editor_undo_redo(editor_manager);
            }
        }
        return shared_ur;
    }

    Ref<IdeamUndoRedo> ideam_ur;
    ideam_ur.instantiate();
    if (EditorUndoRedoManager *editor_manager = get_undo_redo()) {
        ideam_ur->set_editor_undo_redo(editor_manager);
    }
    return ideam_ur;
}

bool IdeamEditorInspectorPlugin::_can_handle(Object *p_object) const {
    (void)p_object;
    return false;
}

void IdeamEditorInspectorPlugin::_parse_begin(Object *p_object) {
    if (!p_object) {
        return;
    }

    if (p_object->has_method("set_undo_redo")) {
        p_object->call("set_undo_redo", resolve_shared_undo_redo());
        return;
    }

    const Variant prop = p_object->get("undo_redo");
    if (prop.get_type() != Variant::NIL) {
        p_object->set("undo_redo", resolve_shared_undo_redo());
    }
}

bool IdeamEditorInspectorPlugin::_parse_property(
        Object *p_object,
        Variant::Type p_type,
        const String &p_name,
        PropertyHint p_hint_type,
        const String &p_hint_string,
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
