#include "godot/procedural_generation/ui/procedural_composer.h"

#include "godot/tools/tool_ui_helpers.h"
#include "godot/worldgen_undo_helper.h"

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#endif
#include <godot_cpp/classes/v_separator.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

using namespace godot;

namespace ideam::godot_ext {

uint64_t ProceduralComposer::shared_instance_id_ = 0ULL;
uint64_t ProceduralComposer::shared_window_id_   = 0ULL;

void ProceduralComposer::_bind_methods() {
    ClassDB::bind_method(D_METHOD("_on_execute_pressed"), &ProceduralComposer::_on_execute_pressed);
    ClassDB::bind_static_method(
        "ProceduralComposer",
        D_METHOD("open_procedural_resource", "resource", "owner"),
        &ProceduralComposer::open_procedural_resource,
        DEFVAL(nullptr)
    );
}

ProceduralComposer::ProceduralComposer() {
    set_workspace_id(StringName(WORKSPACE_ID));
    set_help_topic_id(StringName("IdeamProceduralGeneration"));
}

ProceduralComposer::~ProceduralComposer() {
    if (shared_instance_id_ == get_instance_id()) {
        shared_instance_id_ = 0ULL;
        shared_window_id_   = 0ULL;
    }
}

void ProceduralComposer::_ready() {
    ToolWorkspace::_ready();

    ensure_sidebar_tab("Generators");
    ensure_sidebar_tab("WFC");
    ensure_sidebar_tab("Quantum Darwinism");

    configure_theme_registry("res://addons/ideam/resources/procedural_composer_theme_registry.tres");

    if (tool_context_.is_valid()) {
        tool_context_->set_update_commit_policy(UPDATE_EXPLICIT_TRIGGER);
#ifdef TOOLS_ENABLED
        if (EditorUndoRedoManager *ed_ur = worldgen::detail::find_worldgen_editor_undo_redo()) {
            tool_context_->set_editor_undo_redo(ed_ur);
        }
#endif
    }
}

void ProceduralComposer::_populate_command_bar(HBoxContainer *p_custom_actions) {
    if (!p_custom_actions) {
        return;
    }
    p_custom_actions->add_child(memnew(VSeparator));

    execute_btn_ = memnew(Button);
    execute_btn_->set_text("Generate / Collapse / Stabilize");
    execute_btn_->set_tooltip_text("Explicitly trigger the active procedural, WFC, or Quantum Darwinism solver.");
    execute_btn_->connect("pressed", Callable(this, "_on_execute_pressed"));
    p_custom_actions->add_child(execute_btn_);
}

void ProceduralComposer::_on_execute_pressed() {
    _on_dirty_banner_action_pressed();
}

ProceduralComposer *ProceduralComposer::get_or_create_shared_composer(Control *p_owner) {
    if (p_owner) {
        for (int i = 0; i < p_owner->get_child_count(); ++i) {
            if (auto *existing = Object::cast_to<ProceduralComposer>(p_owner->get_child(i))) {
                return existing;
            }
        }
        auto *embedded = memnew(ProceduralComposer);
        p_owner->add_child(embedded);
        return embedded;
    }

    auto *existing_inst = (shared_instance_id_ != 0ULL)
        ? Object::cast_to<ProceduralComposer>(ObjectDB::get_instance(shared_instance_id_))
        : nullptr;
    auto *existing_win = (shared_window_id_ != 0ULL)
        ? Object::cast_to<Window>(ObjectDB::get_instance(shared_window_id_))
        : nullptr;

    if (existing_inst && existing_win) {
        tool_ui::focus_or_popup_window(existing_win);
        return existing_inst;
    }

    auto *inst = memnew(ProceduralComposer);
    Window *win = ToolWorkspace::create_workspace_window(
        inst,
        "Ideam ProceduralComposer",
        Vector2i(1100, 700)
    );
    shared_instance_id_ = inst ? inst->get_instance_id() : 0ULL;
    shared_window_id_   = win ? win->get_instance_id() : 0ULL;
    return inst;
}

void ProceduralComposer::open_procedural_resource(const Ref<Resource> &p_resource, Control *p_owner) {
    if (p_resource.is_null()) {
        return;
    }
    if (auto *composer = get_or_create_shared_composer(p_owner)) {
        composer->open_asset(p_resource);
    }
}

} // namespace ideam::godot_ext
