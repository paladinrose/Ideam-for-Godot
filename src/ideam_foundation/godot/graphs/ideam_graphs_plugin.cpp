#ifdef TOOLS_ENABLED

#include "godot/graphs/ideam_graphs_plugin.h"
#include "godot/graphs/ideam_graph_inspector.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

using namespace godot;

namespace ideam::godot_ext {

IdeamGraphsPlugin* IdeamGraphsPlugin::singleton = nullptr;

void IdeamGraphsPlugin::_bind_methods() {
    ClassDB::bind_method(D_METHOD("_on_composer_window_closed"), &IdeamGraphsPlugin::_on_composer_window_closed);
    ClassDB::bind_static_method("IdeamGraphsPlugin", D_METHOD("undo_redo"), &IdeamGraphsPlugin::undo_redo);
}

IdeamGraphsPlugin::IdeamGraphsPlugin() {
    singleton = this;
}

IdeamGraphsPlugin::~IdeamGraphsPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamGraphsPlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamGraphs", true);
    register_to_ecosystem("WizardSettings", "IdeamGraphs", String(GRAPHS_SETTINGS_PATH.data()));

    const Ref<ToolContext> shared_ctx = get_or_create_plugin_tool_context();

    Ref<IdeamGraphInspector> insp;
    insp.instantiate();
    insp->set_tool_context(shared_ctx);
    insp->set_editor_undo_redo(get_undo_redo());
    graph_inspector = insp;
    add_inspector_plugin(graph_inspector);

    Ref<ToolDescriptor> desc;
    desc.instantiate();
    desc->set_tool_id(StringName("GraphComposer"));
    desc->set_tier(TOOL_TIER_BRIDGE);
    desc->set_plugin_id(StringName("IdeamGraphs"));
    desc->set_display_name("Graph Composer");
    desc->set_description("Multi-tab editor window host for Ideam DOD graph blueprints.");
    desc->set_handled_classes(PackedStringArray({"IdeamGraphResource"}));
    desc->set_semantic_tags(PackedStringArray({"graphs", "composer", "dod", "topology"}));
    desc->set_help_topic_id(StringName("GraphComposer"));
    ToolRegistry::get_singleton().register_tool_descriptor(desc);
}

void IdeamGraphsPlugin::_exit_tree() {
    if (graph_inspector.is_valid()) {
        remove_inspector_plugin(graph_inspector);
        graph_inspector.unref();
    }

    if (graph_composer_window_id_ != 0u) {
        if (Window* win = Object::cast_to<Window>(ObjectDB::get_instance(ObjectID(graph_composer_window_id_)))) {
            win->queue_free();
        }
        graph_composer_window_id_ = 0u;
    }

    ToolRegistry::get_singleton().unregister_plugin_tools("IdeamGraphs");

    set_plugin_active("IdeamGraphs", false);
    IdeamEditorPlugin::_exit_tree();
}

void IdeamGraphsPlugin::_on_composer_window_closed() {
    if (graph_composer_window_id_ == 0u) {
        return;
    }
    if (Window* win = Object::cast_to<Window>(ObjectDB::get_instance(ObjectID(graph_composer_window_id_)))) {
        win->hide();
    }
}

EditorUndoRedoManager* IdeamGraphsPlugin::undo_redo() {
    if (singleton) {
        return singleton->get_undo_redo();
    }
    return nullptr;
}

Window* IdeamGraphsPlugin::get_shared_composer_window() {
    if (!singleton) {
        return nullptr;
    }

    Window* win = singleton->graph_composer_window_id_ != 0u
            ? Object::cast_to<Window>(ObjectDB::get_instance(ObjectID(singleton->graph_composer_window_id_)))
            : nullptr;

    if (!win) {
        win = memnew(Window);
        win->set_title("Graph Composer");
        win->set_min_size(Vector2i(420, 280));
        win->set_size(Vector2i(1040, 680));
        win->set_transient(false);
        win->set_transient_to_focused(false);
        win->set_exclusive(false);
        win->set_wrap_controls(false);
        win->connect("close_requested", Callable(singleton, "_on_composer_window_closed"));

        if (Engine::get_singleton()->is_editor_hint()) {
            if (EditorInterface* ei = EditorInterface::get_singleton()) {
                if (Control* base = ei->get_base_control()) {
                    base->add_child(win);
                }
            }
        }
        singleton->graph_composer_window_id_ = win->get_instance_id();
    }

    return win;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
