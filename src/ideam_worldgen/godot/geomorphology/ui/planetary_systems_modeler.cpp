#include "godot/geomorphology/ui/planetary_systems_modeler.h"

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

uint64_t PlanetarySystemsModeler::shared_instance_id_ = 0ULL;
uint64_t PlanetarySystemsModeler::shared_window_id_   = 0ULL;

void PlanetarySystemsModeler::_bind_methods() {
    ClassDB::bind_method(D_METHOD("_on_step_sim_pressed"), &PlanetarySystemsModeler::_on_step_sim_pressed);
    ClassDB::bind_static_method(
        "PlanetarySystemsModeler",
        D_METHOD("open_planetary_resource", "resource", "owner"),
        &PlanetarySystemsModeler::open_planetary_resource,
        DEFVAL(nullptr)
    );
}

PlanetarySystemsModeler::PlanetarySystemsModeler() {
    set_workspace_id(StringName(WORKSPACE_ID));
    set_help_topic_id(StringName("IdeamGeomorphology"));
}

PlanetarySystemsModeler::~PlanetarySystemsModeler() {
    if (shared_instance_id_ == get_instance_id()) {
        shared_instance_id_ = 0ULL;
        shared_window_id_   = 0ULL;
    }
}

void PlanetarySystemsModeler::_ready() {
    ToolWorkspace::_ready();

    ensure_sidebar_tab("Geomorphology");
    ensure_sidebar_tab("Climatology");
    ensure_sidebar_tab("Ecology");

    configure_theme_registry("res://addons/ideam/resources/planetary_modeler_theme_registry.tres");

    // Planetary simulations are heavy Tier 2/3 operations -> default to Explicit Trigger
    if (tool_context_.is_valid()) {
        tool_context_->set_update_commit_policy(UPDATE_EXPLICIT_TRIGGER);
#ifdef TOOLS_ENABLED
        if (EditorUndoRedoManager *ed_ur = worldgen::detail::find_worldgen_editor_undo_redo()) {
            tool_context_->set_editor_undo_redo(ed_ur);
        }
#endif
    }
}

void PlanetarySystemsModeler::_populate_command_bar(HBoxContainer *p_custom_actions) {
    if (!p_custom_actions) {
        return;
    }
    p_custom_actions->add_child(memnew(VSeparator));

    step_sim_btn_ = memnew(Button);
    step_sim_btn_->set_text("Simulate / Step Active");
    step_sim_btn_->set_tooltip_text("Explicitly trigger a simulation step on the active planetary resource (Terrain -> Atmosphere -> Biosphere).");
    step_sim_btn_->connect("pressed", Callable(this, "_on_step_sim_pressed"));
    p_custom_actions->add_child(step_sim_btn_);
}

void PlanetarySystemsModeler::_on_step_sim_pressed() {
    if (active_asset_.is_valid() && active_asset_->has_method("step_simulation")) {
        active_asset_->call("step_simulation", 1);
    }
    _on_dirty_banner_action_pressed();
}

void PlanetarySystemsModeler::_on_dirty_banner_action_pressed() {
    ToolWorkspace::_on_dirty_banner_action_pressed();
}

PlanetarySystemsModeler *PlanetarySystemsModeler::get_or_create_shared_modeler(Control *p_owner) {
    if (p_owner) {
        for (int i = 0; i < p_owner->get_child_count(); ++i) {
            if (auto *existing = Object::cast_to<PlanetarySystemsModeler>(p_owner->get_child(i))) {
                return existing;
            }
        }
        auto *embedded = memnew(PlanetarySystemsModeler);
        p_owner->add_child(embedded);
        return embedded;
    }

    auto *existing_inst = (shared_instance_id_ != 0ULL)
        ? Object::cast_to<PlanetarySystemsModeler>(ObjectDB::get_instance(shared_instance_id_))
        : nullptr;
    auto *existing_win = (shared_window_id_ != 0ULL)
        ? Object::cast_to<Window>(ObjectDB::get_instance(shared_window_id_))
        : nullptr;

    if (existing_inst && existing_win) {
        tool_ui::focus_or_popup_window(existing_win);
        return existing_inst;
    }

    auto *inst = memnew(PlanetarySystemsModeler);
    Window *win = ToolWorkspace::create_workspace_window(
        inst,
        "Ideam PlanetarySystemsModeler",
        Vector2i(1180, 740)
    );
    shared_instance_id_ = inst ? inst->get_instance_id() : 0ULL;
    shared_window_id_   = win ? win->get_instance_id() : 0ULL;
    return inst;
}

void PlanetarySystemsModeler::open_planetary_resource(const Ref<Resource> &p_resource, Control *p_owner) {
    if (p_resource.is_null()) {
        return;
    }
    if (auto *modeler = get_or_create_shared_modeler(p_owner)) {
        modeler->open_asset(p_resource);
    }
}

} // namespace ideam::godot_ext
