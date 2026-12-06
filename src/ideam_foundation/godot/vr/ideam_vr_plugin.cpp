#ifdef TOOLS_ENABLED

#include "godot/vr/ideam_vr_plugin.h"

#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

using namespace godot;

namespace ideam::godot_ext {

IdeamVRPlugin *IdeamVRPlugin::singleton_ = nullptr;

void IdeamVRPlugin::_bind_methods() {
    ClassDB::bind_method(D_METHOD("_on_toggle_editor_vr_menu"), &IdeamVRPlugin::_on_toggle_editor_vr_menu);
    ClassDB::bind_method(D_METHOD("get_coordinator"), &IdeamVRPlugin::get_coordinator);
}

IdeamVRPlugin::IdeamVRPlugin() {
    if (!singleton_) {
        singleton_ = this;
    }
}

IdeamVRPlugin::~IdeamVRPlugin() {
    if (singleton_ == this) {
        singleton_ = nullptr;
    }
}

void IdeamVRPlugin::_enter_tree() {
    if (!singleton_) {
        singleton_ = this;
    }

    coordinator_ = memnew(IdeamXRSessionCoordinator);
    coordinator_->set_name("IdeamXRSessionCoordinator");
    add_child(coordinator_);

    vr_debugger_plugin_.instantiate();
    add_debugger_plugin(vr_debugger_plugin_);

    add_tool_menu_item("Ideam/Toggle Editor VR Session", Callable(this, "_on_toggle_editor_vr_menu"));

    auto &reg = ToolRegistry::get_singleton();
    Ref<ToolDescriptor> desc;
    desc.instantiate();
    desc->set_tool_id("IdeamXRSessionCoordinator");
    desc->set_tier(TOOL_TIER_BRIDGE);
    desc->set_plugin_id("IdeamVR");
    desc->set_display_name("XR Session & Playtest Handoff Coordinator");
    desc->set_description(
        "Manages Editor OpenXR ownership, synchronous pre-playtest headset handoff, "
        "playtest headset/monitor switching IPC, and automatic post-playtest VR restoration."
    );

    PackedStringArray handled_classes;
    handled_classes.push_back("IdeamXRSessionCoordinator");
    handled_classes.push_back("IdeamVRSpatialRig3D");
    desc->set_handled_classes(handled_classes);

    PackedStringArray semantic_tags;
    semantic_tags.push_back("vr");
    semantic_tags.push_back("xr");
    semantic_tags.push_back("openxr");
    semantic_tags.push_back("playtest");
    semantic_tags.push_back("handoff");
    semantic_tags.push_back("editor");
    desc->set_semantic_tags(semantic_tags);

    desc->set_help_topic_id("IdeamVR");
    reg.register_tool_descriptor(desc);
    set_plugin_active("IdeamVR", true);
}

void IdeamVRPlugin::_exit_tree() {
    remove_tool_menu_item("Ideam/Toggle Editor VR Session");
    set_plugin_active("IdeamVR", false);

    if (vr_debugger_plugin_.is_valid()) {
        remove_debugger_plugin(vr_debugger_plugin_);
        vr_debugger_plugin_.unref();
    }

    if (coordinator_) {
        coordinator_->end_editor_vr_session();
        coordinator_->queue_free();
        coordinator_ = nullptr;
    }
    if (editor_xr_window_) {
        editor_xr_window_->queue_free();
        editor_xr_window_ = nullptr;
        editor_vr_rig_ = nullptr;
    }

    ToolRegistry::get_singleton().unregister_all_for_plugin("IdeamVR");
    IdeamEditorPlugin::_exit_tree();
    if (singleton_ == this) {
        singleton_ = nullptr;
    }
}

bool IdeamVRPlugin::_build() {
    // Runs synchronously right before Godot launches the playtest child process.
    // Guarantees the Editor releases OpenXR cleanly before runtime XR initialization executes.
    if (coordinator_) {
        coordinator_->prepare_for_playtest_launch();
    }
    return true;
}

void IdeamVRPlugin::_ensure_editor_xr_host() {
    if (!editor_xr_window_) {
        editor_xr_window_ = memnew(Window);
        editor_xr_window_->set_name("IdeamEditorXRWindow");
        editor_xr_window_->set_title("Ideam Editor VR Mirror");
        editor_xr_window_->set_size(Vector2i(1280, 720));
        editor_xr_window_->set_visible(false);
        add_child(editor_xr_window_);
    }
    if (!editor_vr_rig_) {
        editor_vr_rig_ = memnew(IdeamVRSpatialRig3D);
        editor_vr_rig_->set_name("IdeamEditorVRSpatialRig3D");
        editor_xr_window_->add_child(editor_vr_rig_);
        editor_vr_rig_->set_undo_redo(get_or_create_plugin_tool_context()->get_undo_redo());
    }
    _sync_editor_world_3d();
    if (coordinator_) {
        coordinator_->set_editor_xr_viewport(editor_xr_window_);
    }
}

void IdeamVRPlugin::_sync_editor_world_3d() {
    if (!editor_xr_window_) {
        return;
    }
    if (EditorInterface *ei = EditorInterface::get_singleton()) {
        if (Node *root = ei->get_edited_scene_root()) {
            if (Viewport *vp = root->get_viewport()) {
                editor_xr_window_->set_world_3d(vp->get_world_3d());
            }
            if (editor_vr_rig_) {
                editor_vr_rig_->set_target_scene_root(root);
            }
        }
    }
}

void IdeamVRPlugin::_on_toggle_editor_vr_menu() {
    if (!coordinator_) {
        return;
    }
    _ensure_editor_xr_host();
    const bool active = coordinator_->toggle_editor_vr_session();
    if (editor_xr_window_) {
        editor_xr_window_->set_visible(active);
    }
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
