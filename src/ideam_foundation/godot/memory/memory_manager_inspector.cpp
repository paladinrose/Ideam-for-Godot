#ifdef TOOLS_ENABLED

#include "godot/memory/memory_manager_inspector.h"
#include "godot/memory/ideam_memory_plugin.h"
#include "godot/memory/memory_manager_resource.h"
#include "godot/memory/memory_profiler.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/callable.hpp>

using namespace godot;

namespace ideam::godot_ext {

void MemoryManagerInspector::_bind_methods() {
    ClassDB::bind_method(D_METHOD("_on_open_profiler_pressed", "object"), &MemoryManagerInspector::_on_open_profiler_pressed);
}

EditorUndoRedoManager* MemoryManagerInspector::get_undo_redo() const {
    if (EditorUndoRedoManager* plugin_ur = IdeamMemoryPlugin::undo_redo()) {
        return plugin_ur;
    }
    return IdeamEditorInspectorPlugin::get_undo_redo();
}

bool MemoryManagerInspector::_can_handle(Object* p_object) const {
    if (!p_object) {
        return false;
    }
    return Object::cast_to<MemoryManagerResource>(p_object) != nullptr;
}

void MemoryManagerInspector::_parse_begin(Object* p_object) {
    IdeamEditorInspectorPlugin::_parse_begin(p_object);

    Button* open_button = memnew(Button);
    open_button->set_text("Profile Memory");

    Array args;
    args.append(p_object);
    open_button->connect("pressed", Callable(this, "_on_open_profiler_pressed").bindv(args));

    add_custom_control(open_button);
}

bool MemoryManagerInspector::_parse_property(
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

void MemoryManagerInspector::_on_open_profiler_pressed(Object* p_object) {
    auto* raw_resource = Object::cast_to<MemoryManagerResource>(p_object);
    if (!raw_resource) {
        return;
    }

    const Ref<MemoryManagerResource> memory_manager_ref(raw_resource);
    EditorUndoRedoManager* editor_ur = get_undo_redo();
    MemoryProfiler::profile_memory_manager(memory_manager_ref, nullptr, editor_ur);
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
