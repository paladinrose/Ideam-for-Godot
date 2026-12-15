#ifdef TOOLS_ENABLED

#include "godot/graphs/graph_composer.h"
#include "godot/graphs/ideam_graphs_plugin.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/resource_saver.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace ideam::godot_ext {

void GraphComposer::_bind_methods() {
    ClassDB::bind_method(D_METHOD("open_graph", "graph_edit"), &GraphComposer::open_graph);
    ClassDB::bind_method(D_METHOD("close_graph", "graph_edit"), &GraphComposer::close_graph);

    ClassDB::bind_method(D_METHOD("_on_tab_changed", "tab"), &GraphComposer::_on_tab_changed);
    ClassDB::bind_method(D_METHOD("_on_theme_applied", "theme", "index"), &GraphComposer::_on_theme_applied);
    ClassDB::bind_method(D_METHOD("_on_save_pressed"), &GraphComposer::_on_save_pressed);
}

void GraphComposer::_ensure_ui() {
    if (tab_container) {
        return;
    }

    set_anchors_and_offsets_preset(PRESET_FULL_RECT);
    set_h_size_flags(SIZE_EXPAND_FILL);
    set_v_size_flags(SIZE_EXPAND_FILL);

    header_bar = memnew(HBoxContainer);
    add_child(header_bar);

    theme_selector_ui = memnew(ThemeSelector);
    header_bar->add_child(theme_selector_ui);

    save_btn = memnew(Button);
    save_btn->set_text("Save Graph");
    header_bar->add_child(save_btn);

    tab_container = memnew(TabContainer);
    tab_container->set_h_size_flags(SIZE_EXPAND_FILL);
    tab_container->set_v_size_flags(SIZE_EXPAND_FILL);
    add_child(tab_container);

    tab_container->connect("tab_changed", Callable(this, "_on_tab_changed"));
    save_btn->connect("pressed", Callable(this, "_on_save_pressed"));
    theme_selector_ui->connect("theme_applied", Callable(this, "_on_theme_applied"));

    theme_selector_ui->setup("res://addons/ideam/resources/graph_composer_theme_registry.tres");
    theme_selector_ui->select_theme(0);

    active_sessions.reserve(8);
}

void GraphComposer::_ready() {
    _ensure_ui();
}

void GraphComposer::_notification(int /*p_what*/) {}

void GraphComposer::_on_tab_changed(int p_tab) {
    _ensure_ui();
    for (const auto& session : active_sessions) {
        if (session.tab_index == p_tab) {
            theme_selector_ui->select_theme(session.theme_index);
            break;
        }
    }
}

void GraphComposer::_on_theme_applied(const Ref<Theme>& p_theme, int p_index) {
    _ensure_ui();
    const int current_tab = tab_container->get_current_tab();

    if (current_tab < 0) {
        _apply_default_composer_theme(p_theme);
        return;
    }

    for (auto& session : active_sessions) {
        if (session.tab_index == current_tab) {
            session.theme_index = p_index;
            session.editor_node->set_theme(p_theme);
            break;
        }
    }
}

void GraphComposer::_apply_default_composer_theme(const Ref<Theme>& p_theme) {
    set_theme(p_theme);
}

void GraphComposer::_on_save_pressed() {
    _ensure_ui();
    const int current_tab = tab_container->get_current_tab();
    if (current_tab < 0) {
        return;
    }

    IdeamGraphEdit* active_edit = nullptr;
    for (const auto& session : active_sessions) {
        if (session.tab_index == current_tab) {
            active_edit = session.editor_node;
            break;
        }
    }
    if (!active_edit) {
        return;
    }

    const Ref<IdeamGraphResource> blueprint = active_edit->get_blueprint();
    if (blueprint.is_null()) {
        return;
    }

    if (Engine::get_singleton()->is_editor_hint()) {
        const String res_path = blueprint->get_path();
        if (res_path.is_empty() || res_path.contains("::")) {
            UtilityFunctions::printerr("GraphComposer: Cannot save. Graph resource does not have a valid standalone path (res://...).");
            return;
        }

        if (const Ref<MemoryManagerResource> mgr = blueprint->get_memory_manager(); mgr.is_valid()) {
            mgr->serialize_subresources_to_disk();
        }

        const Error err = ResourceSaver::get_singleton()->save(blueprint, res_path);
        if (err == OK) {
            UtilityFunctions::print("GraphComposer: Successfully saved graph resource to ", res_path);
        } else {
            UtilityFunctions::printerr("GraphComposer: Failed to save graph resource. Error code: ", err);
        }
    } else if (has_signal("runtime_save_requested")) {
        emit_signal("runtime_save_requested", active_edit);
    }
}

void GraphComposer::open_graph(IdeamGraphEdit* p_graph_edit) {
    if (!p_graph_edit) {
        return;
    }
    _ensure_ui();

    const Ref<IdeamGraphResource> blueprint = p_graph_edit->get_blueprint();
    if (blueprint.is_null()) {
        UtilityFunctions::printerr("GraphComposer: Attempted to open graph with null blueprint.");
        p_graph_edit->queue_free();
        return;
    }

    const auto* target_key = blueprint.ptr();
    for (const auto& session : active_sessions) {
        if (session.resource_key == target_key) {
            tab_container->set_current_tab(session.tab_index);
            p_graph_edit->queue_free();
            return;
        }
    }

    const String node_name = blueprint->get_name().is_empty() ? String("Untitled Graph") : blueprint->get_name();
    p_graph_edit->set_name(node_name);
    p_graph_edit->set_anchors_and_offsets_preset(PRESET_FULL_RECT);
    p_graph_edit->set_h_size_flags(SIZE_EXPAND_FILL);
    p_graph_edit->set_v_size_flags(SIZE_EXPAND_FILL);

    tab_container->add_child(p_graph_edit);
    const int new_index = tab_container->get_tab_count() - 1;
    tab_container->set_current_tab(new_index);

    active_sessions.push_back({target_key, p_graph_edit, new_index, 0});
    _on_tab_changed(new_index);
}

void GraphComposer::close_graph(IdeamGraphEdit* p_graph_edit) {
    if (!p_graph_edit) {
        return;
    }
    _ensure_ui();

    for (auto it = active_sessions.begin(); it != active_sessions.end(); ++it) {
        if (it->editor_node == p_graph_edit) {
            tab_container->remove_child(p_graph_edit);
            p_graph_edit->queue_free();
            active_sessions.erase(it);

            for (size_t i = 0; i < active_sessions.size(); ++i) {
                active_sessions[i].tab_index = static_cast<int>(i);
            }
            break;
        }
    }
}

Window* GraphComposer::create_runtime_composer_window() {
    Window* runtime_window = memnew(Window);
    runtime_window->set_title("Runtime Graph Composer");
    runtime_window->set_min_size(Vector2i(420, 280));
    runtime_window->set_size(Vector2i(1040, 680));
    runtime_window->set_transient(false);
    runtime_window->set_transient_to_focused(false);
    runtime_window->connect("close_requested", Callable(runtime_window, "queue_free"));

    if (SceneTree* tree = Object::cast_to<SceneTree>(Engine::get_singleton()->get_main_loop())) {
        if (tree->get_root()) {
            tree->get_root()->add_child(runtime_window);
        }
    } else {
        UtilityFunctions::printerr("GraphComposer: Cannot attach runtime window, no SceneTree root found.");
    }

    return runtime_window;
}

void GraphComposer::edit_ideam_graph(IdeamGraphEdit* p_graph_edit, Control* p_owner) {
    if (!p_graph_edit) {
        return;
    }

    GraphComposer* target_composer = nullptr;

    if (p_owner) {
        for (int i = 0; i < p_owner->get_child_count(); ++i) {
            target_composer = Object::cast_to<GraphComposer>(p_owner->get_child(i));
            if (target_composer) {
                break;
            }
        }
        if (!target_composer) {
            target_composer = memnew(GraphComposer);
            p_owner->add_child(target_composer);
        }
    } else {
        Window* target_window = nullptr;
        if (Engine::get_singleton()->is_editor_hint()) {
            target_window = IdeamGraphsPlugin::get_shared_composer_window();
        } else if (SceneTree* tree = Object::cast_to<SceneTree>(Engine::get_singleton()->get_main_loop())) {
            if (tree->get_root()) {
                for (int i = 0; i < tree->get_root()->get_child_count(); ++i) {
                    if (Window* w = Object::cast_to<Window>(tree->get_root()->get_child(i))) {
                        if (w->get_title() == "Runtime Graph Composer") {
                            target_window = w;
                            break;
                        }
                    }
                }
            }
            if (!target_window) {
                target_window = create_runtime_composer_window();
            }
        }

        if (target_window) {
            for (int i = 0; i < target_window->get_child_count(); ++i) {
                target_composer = Object::cast_to<GraphComposer>(target_window->get_child(i));
                if (target_composer) {
                    break;
                }
            }
            if (!target_composer) {
                target_composer = memnew(GraphComposer);
                target_window->add_child(target_composer);
            }
            target_window->popup_centered();
            target_window->grab_focus();
        }
    }

    if (target_composer) {
        target_composer->open_graph(p_graph_edit);
    } else {
        p_graph_edit->queue_free();
    }
}

void GraphComposer::close_ideam_graph(IdeamGraphEdit* p_graph_edit, Control* p_owner) {
    if (!p_graph_edit) {
        return;
    }

    GraphComposer* target_composer = nullptr;

    if (p_owner) {
        for (int i = 0; i < p_owner->get_child_count(); ++i) {
            target_composer = Object::cast_to<GraphComposer>(p_owner->get_child(i));
            if (target_composer) {
                break;
            }
        }
    } else {
        Window* target_window = nullptr;
        if (Engine::get_singleton()->is_editor_hint()) {
            target_window = IdeamGraphsPlugin::get_shared_composer_window();
        } else if (SceneTree* tree = Object::cast_to<SceneTree>(Engine::get_singleton()->get_main_loop())) {
            if (tree->get_root()) {
                for (int i = 0; i < tree->get_root()->get_child_count(); ++i) {
                    if (Window* w = Object::cast_to<Window>(tree->get_root()->get_child(i))) {
                        if (w->get_title() == "Runtime Graph Composer") {
                            target_window = w;
                            break;
                        }
                    }
                }
            }
        }

        if (target_window) {
            for (int i = 0; i < target_window->get_child_count(); ++i) {
                target_composer = Object::cast_to<GraphComposer>(target_window->get_child(i));
                if (target_composer) {
                    break;
                }
            }
        }
    }

    if (target_composer) {
        target_composer->close_graph(p_graph_edit);
    }
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
