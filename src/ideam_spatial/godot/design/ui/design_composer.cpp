#include "godot/design/ui/design_composer.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/tools/tool_registry.h"
#include "godot/tools/tool_ui_helpers.h"

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#endif
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>

using namespace godot;

namespace ideam::godot_ext {

uint64_t DesignComposer::shared_instance_id_ = 0ULL;
uint64_t DesignComposer::shared_window_id_   = 0ULL;

void DesignComposer::_bind_methods() {
    ClassDB::bind_static_method(
        "DesignComposer",
        D_METHOD("open_design_resource", "resource", "owner"),
        &DesignComposer::open_design_resource,
        DEFVAL(nullptr)
    );
}

DesignComposer::DesignComposer() {
    set_workspace_id(StringName(WORKSPACE_ID));
    set_help_topic_id(StringName("IdeamDesign"));
}

DesignComposer::~DesignComposer() {
    if (shared_instance_id_ == get_instance_id()) {
        shared_instance_id_ = 0ULL;
        shared_window_id_   = 0ULL;
    }
}

void DesignComposer::_ready() {
    ToolWorkspace::_ready();

    ensure_sidebar_tab("Blueprints");
    ensure_sidebar_tab("Scaffolds & Rulers");
    ensure_sidebar_tab("Recipes");
    ensure_sidebar_tab("Themes & Styles");

    configure_theme_registry("res://addons/ideam/resources/design_composer_theme_registry.tres");

#ifdef TOOLS_ENABLED
    if (tool_context_.is_valid()) {
        if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
                StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
            if (auto *ed_ur = static_cast<EditorUndoRedoManager *>(hook->service_ptr)) {
                tool_context_->set_editor_undo_redo(ed_ur);
            }
        }
    }
#endif
}

DesignComposer *DesignComposer::get_or_create_shared_composer(Control *p_owner) {
    if (p_owner) {
        for (int i = 0; i < p_owner->get_child_count(); ++i) {
            if (auto *existing = Object::cast_to<DesignComposer>(p_owner->get_child(i))) {
                return existing;
            }
        }
        auto *embedded = memnew(DesignComposer);
        p_owner->add_child(embedded);
        return embedded;
    }

    auto *existing_inst = (shared_instance_id_ != 0ULL)
        ? Object::cast_to<DesignComposer>(ObjectDB::get_instance(shared_instance_id_))
        : nullptr;
    auto *existing_win = (shared_window_id_ != 0ULL)
        ? Object::cast_to<Window>(ObjectDB::get_instance(shared_window_id_))
        : nullptr;

    if (existing_inst && existing_win) {
        tool_ui::focus_or_popup_window(existing_win);
        return existing_inst;
    }

    DesignComposer *inst = memnew(DesignComposer);
    Window *win = ToolWorkspace::create_workspace_window(
        inst,
        "Ideam DesignComposer",
        Vector2i(1100, 700)
    );
    shared_instance_id_ = inst ? inst->get_instance_id() : 0ULL;
    shared_window_id_   = win ? win->get_instance_id() : 0ULL;
    return inst;
}

void DesignComposer::open_design_resource(const Ref<Resource> &p_resource, Control *p_owner) {
    if (p_resource.is_null()) {
        return;
    }
    if (auto *composer = get_or_create_shared_composer(p_owner)) {
        composer->open_asset(p_resource);
    }
}

} // namespace ideam::godot_ext
