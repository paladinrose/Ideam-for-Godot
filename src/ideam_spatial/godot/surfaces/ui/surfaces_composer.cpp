#include "godot/surfaces/ui/surfaces_composer.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/surfaces/cad_surface_resources.h"
#include "godot/surfaces/coons_patch_3d_resource.h"
#include "godot/surfaces/nurbs_patch_3d_resource.h"
#include "godot/surfaces/surface_network_resource.h"
#include "godot/surfaces/ui/surface_patch_control.h"
#include "godot/tools/domain/domain_tool_interface.h"
#include "godot/tools/tool_registry.h"
#include "godot/tools/tool_ui_helpers.h"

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

uint64_t SurfacesComposer::shared_instance_id_ = 0ULL;
uint64_t SurfacesComposer::shared_window_id_   = 0ULL;

void SurfacesComposer::_bind_methods() {
    ClassDB::bind_method(D_METHOD("_on_new_nurbs_pressed"), &SurfacesComposer::_on_new_nurbs_pressed);
    ClassDB::bind_method(D_METHOD("_on_new_coons_pressed"), &SurfacesComposer::_on_new_coons_pressed);
    ClassDB::bind_method(D_METHOD("_on_new_network_pressed"), &SurfacesComposer::_on_new_network_pressed);
    ClassDB::bind_method(D_METHOD("_on_new_loft_pressed"), &SurfacesComposer::_on_new_loft_pressed);
    ClassDB::bind_method(D_METHOD("_on_new_revolve_pressed"), &SurfacesComposer::_on_new_revolve_pressed);
    ClassDB::bind_method(D_METHOD("_on_new_birail_pressed"), &SurfacesComposer::_on_new_birail_pressed);

    ClassDB::bind_static_method(
        "SurfacesComposer",
        D_METHOD("open_surface_resource", "resource", "owner"),
        &SurfacesComposer::open_surface_resource,
        DEFVAL(nullptr)
    );
}

SurfacesComposer::SurfacesComposer() {
    set_workspace_id(StringName(WORKSPACE_ID));
    set_help_topic_id(StringName("IdeamSurfaces"));
}

SurfacesComposer::~SurfacesComposer() {
    if (shared_instance_id_ == get_instance_id()) {
        shared_instance_id_ = 0ULL;
        shared_window_id_   = 0ULL;
    }
}

void SurfacesComposer::_ready() {
    ToolWorkspace::_ready();

    ensure_sidebar_tab("Patches");
    ensure_sidebar_tab("Networks");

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

void SurfacesComposer::_populate_command_bar(HBoxContainer *p_custom_actions) {
    if (!p_custom_actions || btn_new_nurbs_ != nullptr) return;

    p_custom_actions->add_child(memnew(VSeparator));

    auto add_action_btn = [&](const char *p_label, const char *p_sel, const char *p_method) -> Button * {
        Button *b = memnew(Button);
        b->set_text(p_label);
        domain_tool::stamp_ui_selector(b, p_sel);
        b->connect("pressed", Callable(this, p_method));
        p_custom_actions->add_child(b);
        return b;
    };

    btn_new_nurbs_   = add_action_btn("+ NURBS Patch",     "surfaces.composer.new_nurbs",   "_on_new_nurbs_pressed");
    btn_new_coons_   = add_action_btn("+ Gordon/Coons",    "surfaces.composer.new_coons",   "_on_new_coons_pressed");
    btn_new_loft_    = add_action_btn("+ Loft / Ruled",    "surfaces.composer.new_loft",    "_on_new_loft_pressed");
    btn_new_revolve_ = add_action_btn("+ Revolve / Lathe", "surfaces.composer.new_revolve", "_on_new_revolve_pressed");
    btn_new_birail_  = add_action_btn("+ Birail Sweep",    "surfaces.composer.new_birail",  "_on_new_birail_pressed");
    btn_new_network_ = add_action_btn("+ Surface Network", "surfaces.composer.new_network", "_on_new_network_pressed");
}

Control *SurfacesComposer::_create_domain_control_for_asset(const Ref<Resource> &p_asset) {
    if (!p_asset.is_valid()) return nullptr;

    if (Object::cast_to<SurfacePatchResource>(p_asset.ptr()) != nullptr ||
        Object::cast_to<SurfaceNetworkResource>(p_asset.ptr()) != nullptr) {
        auto *ctrl = memnew(SurfacePatchControl);
        ctrl->bind_domain_asset(p_asset, tool_context_);
        return ctrl;
    }

    return ToolWorkspace::_create_domain_control_for_asset(p_asset);
}

void SurfacesComposer::_on_new_nurbs_pressed() {
    Ref<NurbsPatch3DResource> nurbs;
    nurbs.instantiate();
    nurbs->set_patch_name("NURBS Patch");
    open_asset(nurbs, "Patches");
}

void SurfacesComposer::_on_new_coons_pressed() {
    Ref<CoonsPatch3DResource> coons;
    coons.instantiate();
    coons->set_patch_name("Gordon/Coons Patch");
    open_asset(coons, "Patches");
}

void SurfacesComposer::_on_new_network_pressed() {
    Ref<SurfaceNetworkResource> net;
    net.instantiate();
    net->set_network_name("Surface Network");
    open_asset(net, "Networks");
}

void SurfacesComposer::_on_new_loft_pressed() {
    Ref<LoftSurface3DResource> loft;
    loft.instantiate();
    loft->set_patch_name("Loft / Ruled Surface");
    open_asset(loft, "Patches");
}

void SurfacesComposer::_on_new_revolve_pressed() {
    Ref<RevolveSurface3DResource> rev;
    rev.instantiate();
    rev->set_patch_name("Revolve / Lathe Surface");
    open_asset(rev, "Patches");
}

void SurfacesComposer::_on_new_birail_pressed() {
    Ref<BirailSweepSurface3DResource> bi;
    bi.instantiate();
    bi->set_patch_name("Birail Sweep Surface");
    open_asset(bi, "Patches");
}

SurfacesComposer *SurfacesComposer::get_or_create_shared_composer(Control *p_owner) {
    if (p_owner) {
        for (int i = 0; i < p_owner->get_child_count(); ++i) {
            if (auto *existing = Object::cast_to<SurfacesComposer>(p_owner->get_child(i))) {
                return existing;
            }
        }
        SurfacesComposer *embedded = memnew(SurfacesComposer);
        p_owner->add_child(embedded);
        return embedded;
    }

    auto *existing_inst = (shared_instance_id_ != 0ULL)
        ? Object::cast_to<SurfacesComposer>(ObjectDB::get_instance(shared_instance_id_))
        : nullptr;
    auto *existing_win = (shared_window_id_ != 0ULL)
        ? Object::cast_to<Window>(ObjectDB::get_instance(shared_window_id_))
        : nullptr;

    if (existing_inst && existing_win) {
        tool_ui::focus_or_popup_window(existing_win);
        return existing_inst;
    }

    SurfacesComposer *inst = memnew(SurfacesComposer);
    Window *win = ToolWorkspace::create_workspace_window(
        inst,
        "Ideam Surfaces Composer",
        Vector2i(1140, 720)
    );
    shared_instance_id_ = inst ? inst->get_instance_id() : 0ULL;
    shared_window_id_   = win ? win->get_instance_id() : 0ULL;
    return inst;
}

void SurfacesComposer::open_surface_resource(const Ref<Resource> &p_resource, Control *p_owner) {
    if (SurfacesComposer *composer = get_or_create_shared_composer(p_owner)) {
        if (p_resource.is_valid()) {
            composer->open_asset(p_resource);
        }
    }
}

} // namespace ideam::godot_ext
