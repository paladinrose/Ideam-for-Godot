#ifdef TOOLS_ENABLED

#include "godot/cinematography/editor/cinematography_inspector.h"

#include "godot/cinematography/camera_lens_profile_resource.h"
#include "godot/cinematography/camera_rig_3d.h"
#include "godot/cinematography/data_oriented_cinematography.h"
#include "godot/cinematography/layered_camera_rig_3d.h"
#include "godot/cinematography/shadow_node_3d.h"
#include "godot/geometry/geometry_resource.h"
#include "godot/tools/tool_registry.h"
#include "godot/tools/tool_ui_helpers.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/classes/xr_camera3d.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

void CinematographyInspector::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("_on_sync_now_pressed"), &CinematographyInspector::_on_sync_now_pressed);
    ClassDB::bind_method(D_METHOD("_on_portal_preset_pressed"), &CinematographyInspector::_on_portal_preset_pressed);
    ClassDB::bind_method(D_METHOD("_on_skybox_preset_pressed"), &CinematographyInspector::_on_skybox_preset_pressed);
    ClassDB::bind_method(D_METHOD("_on_step_coordinator_pressed"), &CinematographyInspector::_on_step_coordinator_pressed);
    ClassDB::bind_method(D_METHOD("_on_help_pressed"), &CinematographyInspector::_on_help_pressed);
}

godot::EditorUndoRedoManager *CinematographyInspector::get_undo_redo() const {
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
        return static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr);
    }
    return IdeamEditorInspectorPlugin::get_undo_redo();
}

bool CinematographyInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) {
        return false;
    }
    return godot::Object::cast_to<ShadowNode3D>(p_object) != nullptr ||
           godot::Object::cast_to<LayeredCameraRig3D>(p_object) != nullptr ||
           godot::Object::cast_to<CameraLensProfileResource>(p_object) != nullptr ||
           godot::Object::cast_to<CameraRig3D>(p_object) != nullptr ||
           godot::Object::cast_to<DataOrientedCinematography>(p_object) != nullptr ||
           godot::Object::cast_to<godot::XRCamera3D>(p_object) != nullptr ||
           godot::Object::cast_to<godot::Camera3D>(p_object) != nullptr;
}

void CinematographyInspector::_parse_begin(godot::Object *p_object) {
    if (!p_object) {
        return;
    }

    IdeamEditorInspectorPlugin::_parse_begin(p_object);
    current_object_id_ = godot::ObjectID(p_object->get_instance_id());
    summary_label_id_  = godot::ObjectID();

    tool_ui::InspectorHeaderSpec spec;
    spec.title                = "IdeamCinematography";
    spec.header_selector      = "cinematography.inspector.header";
    spec.help_tooltip         = "Open IdeamTutorials help for IdeamCinematography";
    spec.help_button_selector = "cinematography.inspector.help";
    spec.on_help_pressed      = godot::Callable(this, "_on_help_pressed");
    tool_ui::add_inspector_header_bar(this, spec);

    godot::VBoxContainer *sec = tool_ui::create_inspector_section(nullptr, "", "cinematography.inspector.summary");
    auto *lbl = memnew(godot::Label);
    lbl->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);

    if (auto *sh = godot::Object::cast_to<ShadowNode3D>(p_object)) {
        lbl->set_text(godot::vformat(
            "ShadowNode3D — %s | Space: %d | XR Eye Mode: %d",
            sh->is_enabled() ? "Enabled" : "Disabled",
            sh->get_space_mode(),
            sh->get_xr_eye_mode()
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this,
            "Sync Shadow Transform Now",
            "Evaluate scalars, offsets, and anchors immediately",
            godot::Callable(this, "_on_sync_now_pressed"),
            "cinematography.inspector.sync_shadow"
        );
        tool_ui::add_inspector_action_button(
            this,
            "Apply 3D Skybox Preset (1/16)",
            "Configure ShadowNode3D for miniature Valve-style 3D skybox tracking",
            godot::Callable(this, "_on_skybox_preset_pressed"),
            "cinematography.inspector.skybox_preset"
        );
        return;
    }

    if (auto *lr = godot::Object::cast_to<LayeredCameraRig3D>(p_object)) {
        lbl->set_text(godot::vformat(
            "LayeredCameraRig3D — Role: %d | XR Stereo: %s (%d eye(s))",
            lr->get_layer_role(),
            lr->is_xr_stereo_active() ? "Active" : "Mono",
            lr->get_active_eye_count()
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this,
            "Sync Layered Cameras Now",
            "Synchronize SubViewports, optical profile, and XR stereo frustums",
            godot::Callable(this, "_on_sync_now_pressed"),
            "cinematography.inspector.sync_layered"
        );
        tool_ui::add_inspector_action_button(
            this,
            "Apply Portal Preset",
            "Configure 180-deg portal relative tracking, 1:1 XR IPD, and oblique clip plane",
            godot::Callable(this, "_on_portal_preset_pressed"),
            "cinematography.inspector.portal_preset"
        );
        tool_ui::add_inspector_action_button(
            this,
            "Apply 3D Skybox Preset (1/16)",
            "Configure miniature 3D skybox scale, isolated cull mask, and scaled XR IPD",
            godot::Callable(this, "_on_skybox_preset_pressed"),
            "cinematography.inspector.skybox_preset"
        );
        return;
    }

    if (auto *rig = godot::Object::cast_to<CameraRig3D>(p_object)) {
        lbl->set_text(godot::vformat(
            "CameraRig3D — %s | Priority: %d | Mode: %d | XR Comfort: %d",
            rig->is_active() ? "Active" : "Inactive",
            rig->get_priority(),
            rig->get_rig_mode(),
            rig->get_xr_comfort_mode()
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this,
            "Evaluate Camera Rig Now",
            "Evaluate follow/rail/orbit/comfort pose immediately",
            godot::Callable(this, "_on_sync_now_pressed"),
            "cinematography.inspector.eval_rig"
        );
        return;
    }

    if (auto *doc = godot::Object::cast_to<DataOrientedCinematography>(p_object)) {
        const godot::Dictionary tel = doc->get_telemetry();
        lbl->set_text(godot::vformat(
            "DataOrientedCinematography — Shadows: %d | Layered: %d | Rigs: %d | XR Stereo: %s",
            static_cast<int32_t>(tel.get("registered_shadow_nodes", 0)),
            static_cast<int32_t>(tel.get("registered_layered_rigs", 0)),
            static_cast<int32_t>(tel.get("registered_camera_rigs", 0)),
            static_cast<bool>(tel.get("xr_stereo_active", false)) ? "Yes" : "No"
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this,
            "Step Cinematography Batch",
            "Run CinematographyDOD rig blend, shadow batch, layered sync, and frustum snapshot",
            godot::Callable(this, "_on_step_coordinator_pressed"),
            "cinematography.inspector.step_batch"
        );
        return;
    }

    if (auto *prof = godot::Object::cast_to<CameraLensProfileResource>(p_object)) {
        lbl->set_text(godot::vformat(
            "CameraLensProfileResource — FOV: %.1f | Clip: [%.3f, %.1f] | Mask: 0x%X",
            prof->get_fov(),
            prof->get_near_plane(),
            prof->get_far_plane(),
            prof->get_cull_mask()
        ));
        sec->add_child(lbl);
        add_custom_control(sec);
        return;
    }

    if (auto *xr_cam = godot::Object::cast_to<godot::XRCamera3D>(p_object)) {
        lbl->set_text(godot::vformat(
            "XRCamera3D — Near: %.3f | Far: %.1f | Cull Mask: 0x%X",
            xr_cam->get_near(),
            xr_cam->get_far(),
            xr_cam->get_cull_mask()
        ));
        sec->add_child(lbl);
        add_custom_control(sec);
        return;
    }

    if (auto *cam = godot::Object::cast_to<godot::Camera3D>(p_object)) {
        lbl->set_text(godot::vformat(
            "Camera3D — FOV: %.1f | Clip: [%.3f, %.1f] | Cull Mask: 0x%X",
            cam->get_fov(),
            cam->get_near(),
            cam->get_far(),
            cam->get_cull_mask()
        ));
        sec->add_child(lbl);
        add_custom_control(sec);
    }
}

void CinematographyInspector::_on_sync_now_pressed() {
    if (!current_object_id_.is_valid()) return;
    godot::Object *obj = godot::ObjectDB::get_instance(current_object_id_);
    if (auto *sh = godot::Object::cast_to<ShadowNode3D>(obj)) {
        const godot::Transform3D xf = sh->sync_now(0.0f);
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text(godot::vformat("ShadowNode3D synced — Origin: (%.2f, %.2f, %.2f)", xf.origin.x, xf.origin.y, xf.origin.z));
        }
    } else if (auto *lr = godot::Object::cast_to<LayeredCameraRig3D>(obj)) {
        lr->sync_now(0.0f);
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text(godot::vformat(
                "LayeredCameraRig3D synced — XR Stereo: %s (%d eye(s))",
                lr->is_xr_stereo_active() ? "Active" : "Mono",
                lr->get_active_eye_count()
            ));
        }
    } else if (auto *rig = godot::Object::cast_to<CameraRig3D>(obj)) {
        const godot::Transform3D xf = rig->evaluate_rig(0.016f);
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text(godot::vformat("CameraRig3D evaluated — Origin: (%.2f, %.2f, %.2f)", xf.origin.x, xf.origin.y, xf.origin.z));
        }
    }
}

void CinematographyInspector::_on_portal_preset_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *lr = godot::Object::cast_to<LayeredCameraRig3D>(godot::ObjectDB::get_instance(current_object_id_))) {
        lr->apply_portal_preset();
        lr->notify_property_list_changed();
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text("Applied Portal Preset (180-deg flip, 1:1 XR IPD, oblique clip plane).");
        }
    }
}

void CinematographyInspector::_on_skybox_preset_pressed() {
    if (!current_object_id_.is_valid()) return;
    godot::Object *obj = godot::ObjectDB::get_instance(current_object_id_);
    if (auto *sh = godot::Object::cast_to<ShadowNode3D>(obj)) {
        sh->configure_skybox_3d(0.0625f);
        sh->notify_property_list_changed();
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text("Configured ShadowNode3D for 3D Skybox (1/16 scale).");
        }
    } else if (auto *lr = godot::Object::cast_to<LayeredCameraRig3D>(obj)) {
        lr->apply_skybox_3d_preset(0.0625f, 1u << 19);
        lr->notify_property_list_changed();
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text("Applied 3D Skybox Preset (1/16 scale, layer 20, scaled XR IPD).");
        }
    }
}

void CinematographyInspector::_on_step_coordinator_pressed() {
    if (!current_object_id_.is_valid()) return;
    auto *doc = godot::Object::cast_to<DataOrientedCinematography>(godot::ObjectDB::get_instance(current_object_id_));
    if (!doc) return;
    const int32_t writes = doc->step_batch(0.016f);
    const godot::Dictionary tel = doc->get_telemetry();
    if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
        lbl->set_text(godot::vformat(
            "Stepped — Shadows: %d | Eyes: %d | Rigs: %d | Writes: %d",
            static_cast<int32_t>(tel.get("synced_shadow_nodes", 0)),
            static_cast<int32_t>(tel.get("synced_stereo_eyes", 0)),
            static_cast<int32_t>(tel.get("active_camera_rigs", 0)),
            writes
        ));
    }
}

void CinematographyInspector::_on_help_pressed() {
    ToolRegistry::get_singleton().dispatch_help_request(
        godot::StringName("IdeamCinematography"),
        "cinematography.inspector",
        godot::Dictionary()
    );
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
