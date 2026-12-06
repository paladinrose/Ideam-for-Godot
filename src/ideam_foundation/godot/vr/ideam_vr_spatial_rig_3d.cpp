#include "godot/vr/ideam_vr_spatial_rig_3d.h"

#include "godot/tools/tool_registry.h"
#include "godot/utilities/node_lookup_helpers.h"
#include "godot/vr/ideam_xr_session_coordinator.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/physics_direct_space_state3d.hpp>
#include <godot_cpp/classes/physics_ray_query_parameters3d.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_selection.hpp>
#endif

#include <algorithm>
#include <cmath>

using namespace godot;

namespace ideam::godot_ext {

void IdeamVRSpatialRig3D::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_control_map", "control_map"), &IdeamVRSpatialRig3D::set_control_map);
    ClassDB::bind_method(D_METHOD("get_control_map"), &IdeamVRSpatialRig3D::get_control_map);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "control_map", PROPERTY_HINT_RESOURCE_TYPE, "Resource"),
        "set_control_map",
        "get_control_map"
    );

    ClassDB::bind_method(D_METHOD("apply_locomotion_profile", "profile"), &IdeamVRSpatialRig3D::apply_locomotion_profile);

    ClassDB::bind_method(D_METHOD("set_undo_redo", "undo_redo"), &IdeamVRSpatialRig3D::set_undo_redo);
    ClassDB::bind_method(D_METHOD("get_undo_redo"), &IdeamVRSpatialRig3D::get_undo_redo);

    ClassDB::bind_method(D_METHOD("set_fly_speed", "speed"), &IdeamVRSpatialRig3D::set_fly_speed);
    ClassDB::bind_method(D_METHOD("get_fly_speed"), &IdeamVRSpatialRig3D::get_fly_speed);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "fly_speed", PROPERTY_HINT_RANGE, "0.2,30.0,0.1,suffix:m/s"),
        "set_fly_speed",
        "get_fly_speed"
    );

    ClassDB::bind_method(D_METHOD("set_vertical_speed", "speed"), &IdeamVRSpatialRig3D::set_vertical_speed);
    ClassDB::bind_method(D_METHOD("get_vertical_speed"), &IdeamVRSpatialRig3D::get_vertical_speed);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "vertical_speed", PROPERTY_HINT_RANGE, "0.2,30.0,0.1,suffix:m/s"),
        "set_vertical_speed",
        "get_vertical_speed"
    );

    ClassDB::bind_method(D_METHOD("set_snap_turn_degrees", "degrees"), &IdeamVRSpatialRig3D::set_snap_turn_degrees);
    ClassDB::bind_method(D_METHOD("get_snap_turn_degrees"), &IdeamVRSpatialRig3D::get_snap_turn_degrees);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "snap_turn_degrees", PROPERTY_HINT_RANGE, "5.0,180.0,1.0,suffix:deg"),
        "set_snap_turn_degrees",
        "get_snap_turn_degrees"
    );

    ClassDB::bind_method(D_METHOD("set_smooth_turn_speed_deg", "deg_per_sec"), &IdeamVRSpatialRig3D::set_smooth_turn_speed_deg);
    ClassDB::bind_method(D_METHOD("get_smooth_turn_speed_deg"), &IdeamVRSpatialRig3D::get_smooth_turn_speed_deg);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "smooth_turn_speed_deg", PROPERTY_HINT_RANGE, "10.0,360.0,5.0,suffix:deg/s"),
        "set_smooth_turn_speed_deg",
        "get_smooth_turn_speed_deg"
    );

    ClassDB::bind_method(D_METHOD("set_use_snap_turn", "snap"), &IdeamVRSpatialRig3D::set_use_snap_turn);
    ClassDB::bind_method(D_METHOD("get_use_snap_turn"), &IdeamVRSpatialRig3D::get_use_snap_turn);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_snap_turn"), "set_use_snap_turn", "get_use_snap_turn");

    ClassDB::bind_method(D_METHOD("set_right_hand_dominant", "right_hand"), &IdeamVRSpatialRig3D::set_right_hand_dominant);
    ClassDB::bind_method(D_METHOD("get_right_hand_dominant"), &IdeamVRSpatialRig3D::get_right_hand_dominant);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "right_hand_dominant"), "set_right_hand_dominant", "get_right_hand_dominant");

    ClassDB::bind_method(D_METHOD("set_wrist_inspector_visible", "visible"), &IdeamVRSpatialRig3D::set_wrist_inspector_visible);
    ClassDB::bind_method(D_METHOD("is_wrist_inspector_visible"), &IdeamVRSpatialRig3D::is_wrist_inspector_visible);

    ClassDB::bind_method(D_METHOD("set_target_scene_root", "root"), &IdeamVRSpatialRig3D::set_target_scene_root);
    ClassDB::bind_method(D_METHOD("get_target_scene_root"), &IdeamVRSpatialRig3D::get_target_scene_root);

    ClassDB::bind_method(
        D_METHOD("set_scene_tree_visualizer_enabled", "enabled"),
        &IdeamVRSpatialRig3D::set_scene_tree_visualizer_enabled
    );
    ClassDB::bind_method(
        D_METHOD("is_scene_tree_visualizer_enabled"),
        &IdeamVRSpatialRig3D::is_scene_tree_visualizer_enabled
    );

    ClassDB::bind_method(D_METHOD("set_scene_tree_panel_visible", "visible"), &IdeamVRSpatialRig3D::set_scene_tree_panel_visible);
    ClassDB::bind_method(D_METHOD("is_scene_tree_panel_visible"), &IdeamVRSpatialRig3D::is_scene_tree_panel_visible);

    ClassDB::bind_method(D_METHOD("select_node", "node"), &IdeamVRSpatialRig3D::select_node);
    ClassDB::bind_method(D_METHOD("select_any_node", "node"), &IdeamVRSpatialRig3D::select_any_node);
    ClassDB::bind_method(D_METHOD("get_selected_node"), &IdeamVRSpatialRig3D::get_selected_node);

    ClassDB::bind_method(D_METHOD("get_xr_origin"), &IdeamVRSpatialRig3D::get_xr_origin);
    ClassDB::bind_method(D_METHOD("get_xr_camera"), &IdeamVRSpatialRig3D::get_xr_camera);
    ClassDB::bind_method(D_METHOD("get_ui_atlas"), &IdeamVRSpatialRig3D::get_ui_atlas);
    ClassDB::bind_method(D_METHOD("get_runtime_inspector"), &IdeamVRSpatialRig3D::get_runtime_inspector);
    ClassDB::bind_method(D_METHOD("get_gizmo_session"), &IdeamVRSpatialRig3D::get_gizmo_session);
    ClassDB::bind_method(D_METHOD("get_callout_pool"), &IdeamVRSpatialRig3D::get_callout_pool);
    ClassDB::bind_method(D_METHOD("get_labeller_3d"), &IdeamVRSpatialRig3D::get_labeller_3d);
    ClassDB::bind_method(D_METHOD("get_scene_tree_visualizer"), &IdeamVRSpatialRig3D::get_scene_tree_visualizer);
    ClassDB::bind_method(D_METHOD("get_scene_tree_control"), &IdeamVRSpatialRig3D::get_scene_tree_control);
    ClassDB::bind_method(D_METHOD("get_scene_tree_panel"), &IdeamVRSpatialRig3D::get_scene_tree_panel);

    ClassDB::bind_method(D_METHOD("_on_coordinator_snapshot_requested"), &IdeamVRSpatialRig3D::_on_coordinator_snapshot_requested);
    ClassDB::bind_method(D_METHOD("_on_coordinator_restored", "snapshot"), &IdeamVRSpatialRig3D::_on_coordinator_restored);
    ClassDB::bind_method(D_METHOD("_on_tree_panel_node_selected", "node"), &IdeamVRSpatialRig3D::_on_tree_panel_node_selected);
    ClassDB::bind_method(D_METHOD("_on_tree_visualizer_toggled", "enabled"), &IdeamVRSpatialRig3D::_on_tree_visualizer_toggled);
    ClassDB::bind_method(D_METHOD("_on_tree_visualizer_xray_toggled", "xray"), &IdeamVRSpatialRig3D::_on_tree_visualizer_xray_toggled);

    ADD_SIGNAL(MethodInfo("node_selected", PropertyInfo(Variant::OBJECT, "node", PROPERTY_HINT_NODE_TYPE, "Node")));
}

void IdeamVRSpatialRig3D::_ready() {
    set_meta("ideam_vr_internal", true);
    if (undo_redo_.is_null()) {
        undo_redo_.instantiate();
    }
    _ensure_rig_nodes();
    _sync_from_control_map();

    if (Node *pending_root = get_target_scene_root()) {
        set_target_scene_root(pending_root);
    } else {
        const bool in_editor = Engine::get_singleton() && Engine::get_singleton()->is_editor_hint();
        if (!in_editor && get_tree()) {
            set_target_scene_root(get_tree()->get_current_scene());
        }
    }

    if (IdeamXRSessionCoordinator *coord = IdeamXRSessionCoordinator::get_singleton()) {
        if (!coord->is_connected("editor_vr_snapshot_requested", Callable(this, "_on_coordinator_snapshot_requested"))) {
            coord->connect("editor_vr_snapshot_requested", Callable(this, "_on_coordinator_snapshot_requested"));
        }
        if (!coord->is_connected("editor_vr_restored", Callable(this, "_on_coordinator_restored"))) {
            coord->connect("editor_vr_restored", Callable(this, "_on_coordinator_restored"));
        }
    }

    set_process(true);
}

void IdeamVRSpatialRig3D::_exit_tree() {
    if (IdeamXRSessionCoordinator *coord = IdeamXRSessionCoordinator::get_singleton()) {
        if (coord->is_connected("editor_vr_snapshot_requested", Callable(this, "_on_coordinator_snapshot_requested"))) {
            coord->disconnect("editor_vr_snapshot_requested", Callable(this, "_on_coordinator_snapshot_requested"));
        }
        if (coord->is_connected("editor_vr_restored", Callable(this, "_on_coordinator_restored"))) {
            coord->disconnect("editor_vr_restored", Callable(this, "_on_coordinator_restored"));
        }
    }
}

void IdeamVRSpatialRig3D::_ensure_rig_nodes() {
    if (!xr_origin_) {
        xr_origin_ = memnew(XROrigin3D);
        xr_origin_->set_name("XROrigin3D");
        add_child(xr_origin_);
    }
    if (!xr_camera_) {
        xr_camera_ = memnew(XRCamera3D);
        xr_camera_->set_name("XRCamera3D");
        xr_origin_->add_child(xr_camera_);
    }
    if (!left_controller_) {
        left_controller_ = memnew(XRController3D);
        left_controller_->set_name("LeftController");
        left_controller_->set_tracker("left_hand");
        left_controller_->set_pose_name("aim");
        xr_origin_->add_child(left_controller_);
    }
    if (!right_controller_) {
        right_controller_ = memnew(XRController3D);
        right_controller_->set_name("RightController");
        right_controller_->set_tracker("right_hand");
        right_controller_->set_pose_name("aim");
        xr_origin_->add_child(right_controller_);
    }
    if (!left_pointer_) {
        left_pointer_ = memnew(SpatialPointer3D);
        left_pointer_->set_name("LeftSpatialPointer");
        left_controller_->add_child(left_pointer_);
    }
    if (!right_pointer_) {
        right_pointer_ = memnew(SpatialPointer3D);
        right_pointer_->set_name("RightSpatialPointer");
        right_controller_->add_child(right_pointer_);
    }
    if (!ui_atlas_) {
        ui_atlas_ = memnew(UIAtlasSubViewport);
        ui_atlas_->set_name("SharedUIAtlasSubViewport");
        add_child(ui_atlas_);
    }
    if (!runtime_inspector_) {
        runtime_inspector_ = memnew(RuntimeInspector);
        runtime_inspector_->set_name("VRRuntimeInspector");
        runtime_inspector_->set_custom_minimum_size(Vector2(520.0f, 640.0f));
        runtime_inspector_->set_size(Vector2(520.0f, 640.0f));
    }
    XRController3D *offhand = right_hand_dominant_ ? left_controller_ : right_controller_;
    if (!wrist_inspector_panel_) {
        wrist_inspector_panel_ = memnew(Control3D);
        wrist_inspector_panel_->set_name("WristInspectorPanel3D");
        wrist_inspector_panel_->set_panel_size(Vector2(0.42f, 0.52f));
        wrist_inspector_panel_->set_curvature_radians(0.45f);
        wrist_inspector_panel_->set_position(Vector3(0.0f, 0.16f, -0.18f));
        wrist_inspector_panel_->set_rotation_degrees(Vector3(-25.0f, 0.0f, 0.0f));
        offhand->add_child(wrist_inspector_panel_);
        wrist_inspector_panel_->set_atlas_viewport(ui_atlas_);
        wrist_inspector_panel_->set_bound_control(runtime_inspector_);
    }
    if (!gizmo_session_) {
        gizmo_session_ = memnew(IdeamGizmoSession);
        gizmo_session_->set_name("VRGizmoSession");
        add_child(gizmo_session_);
        gizmo_session_->set_camera(xr_camera_);
    }
    if (!callout_pool_) {
        callout_pool_ = memnew(Control3DPool);
        callout_pool_->set_name("VRCalloutPool");
        add_child(callout_pool_);
        callout_pool_->set_atlas_viewport(ui_atlas_);
    }
    if (!labeller_3d_) {
        labeller_3d_ = memnew(Labeller3D);
        labeller_3d_->set_name("VRLabeller3D");
        xr_camera_->add_child(labeller_3d_);
        labeller_3d_->set_control_pool(callout_pool_);
    }
    if (!scene_tree_visualizer_) {
        scene_tree_visualizer_ = memnew(SpatialSceneTreeVisualizer3D);
        scene_tree_visualizer_->set_name("VRSceneTreeVisualizer3D");
        scene_tree_visualizer_->set_meta("ideam_vr_internal", true);
        add_child(scene_tree_visualizer_);
    }
    if (!scene_tree_control_) {
        scene_tree_control_ = memnew(RuntimeSceneTreeControl);
        scene_tree_control_->set_name("VRRuntimeSceneTreeControl");
        scene_tree_control_->set_custom_minimum_size(Vector2(420.0f, 600.0f));
        scene_tree_control_->set_size(Vector2(420.0f, 600.0f));
        scene_tree_control_->connect("node_selected", Callable(this, "_on_tree_panel_node_selected"));
        scene_tree_control_->connect("visualizer_toggled", Callable(this, "_on_tree_visualizer_toggled"));
        scene_tree_control_->connect("visualizer_xray_toggled", Callable(this, "_on_tree_visualizer_xray_toggled"));
    }
    if (!scene_tree_panel_) {
        scene_tree_panel_ = memnew(Control3D);
        scene_tree_panel_->set_name("WristSceneTreePanel3D");
        scene_tree_panel_->set_panel_size(Vector2(0.36f, 0.48f));
        scene_tree_panel_->set_curvature_radians(0.40f);
        scene_tree_panel_->set_position(Vector3(-0.42f, 0.16f, -0.14f));
        scene_tree_panel_->set_rotation_degrees(Vector3(-25.0f, 18.0f, 0.0f));
        offhand->add_child(scene_tree_panel_);
        scene_tree_panel_->set_atlas_viewport(ui_atlas_);
        scene_tree_panel_->set_bound_control(scene_tree_control_);
    }
}

void IdeamVRSpatialRig3D::_reparent_wrist_panels() {
    XRController3D *offhand = right_hand_dominant_ ? left_controller_ : right_controller_;
    if (!offhand) {
        return;
    }

    auto reparent_if_needed = [offhand](Control3D *p_panel) {
        if (!p_panel || p_panel->get_parent() == offhand) {
            return;
        }
        const Vector3 local_pos = p_panel->get_position();
        const Vector3 local_rot = p_panel->get_rotation();
        if (Node *prev_parent = p_panel->get_parent()) {
            prev_parent->remove_child(p_panel);
        }
        offhand->add_child(p_panel);
        p_panel->set_position(local_pos);
        p_panel->set_rotation(local_rot);
    };

    reparent_if_needed(wrist_inspector_panel_);
    reparent_if_needed(scene_tree_panel_);
}

void IdeamVRSpatialRig3D::_apply_locomotion_pod(const VRLocomotionProfilePOD &p_profile) {
    set_fly_speed(p_profile.fly_speed);
    set_vertical_speed(p_profile.vertical_speed);
    set_snap_turn_degrees(p_profile.snap_turn_degrees);
    set_smooth_turn_speed_deg(p_profile.smooth_turn_speed_deg);
    set_use_snap_turn(p_profile.use_snap_turn != 0u);
    set_right_hand_dominant(p_profile.right_hand_dominant != 0u);
}

void IdeamVRSpatialRig3D::apply_locomotion_profile(const Dictionary &p_profile) {
    if (p_profile.has("fly_speed")) {
        set_fly_speed(static_cast<float>(p_profile["fly_speed"]));
    }
    if (p_profile.has("vertical_speed")) {
        set_vertical_speed(static_cast<float>(p_profile["vertical_speed"]));
    }
    if (p_profile.has("snap_turn_degrees")) {
        set_snap_turn_degrees(static_cast<float>(p_profile["snap_turn_degrees"]));
    }
    if (p_profile.has("smooth_turn_speed_deg")) {
        set_smooth_turn_speed_deg(static_cast<float>(p_profile["smooth_turn_speed_deg"]));
    }
    if (p_profile.has("use_snap_turn")) {
        set_use_snap_turn(static_cast<bool>(p_profile["use_snap_turn"]));
    }
    if (p_profile.has("right_hand_dominant")) {
        set_right_hand_dominant(static_cast<bool>(p_profile["right_hand_dominant"]));
    }
}

void IdeamVRSpatialRig3D::_sync_from_control_map() {
    if (control_map_.is_null()) {
        return;
    }

    // 1. Prefer neutral Tier 0 ToolRegistry service hook registered by higher packs (e.g., games).
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(VR_LOCOMOTION_SERVICE_ID)) {
        if (hook->service_ptr) {
            VRLocomotionProfilePOD pod;
            const auto *provider = static_cast<const IVRLocomotionProfileProvider *>(hook->service_ptr);
            if (provider->resolve_locomotion_profile(control_map_.ptr(), pod)) {
                _apply_locomotion_pod(pod);
                return;
            }
        }
        if (hook->invoke) {
            Dictionary args;
            args["control_map"] = control_map_;
            const Variant result = hook->invoke(StringName("resolve_locomotion_profile"), args);
            if (result.get_type() == Variant::DICTIONARY) {
                apply_locomotion_profile(static_cast<Dictionary>(result));
                return;
            }
        }
    }

    // 2. Fallback: duck-typed property inspection on arbitrary Resource subclasses.
    Resource *map_ptr = control_map_.ptr();
    if (detail::object_has_property(map_ptr, StringName("vr_fly_speed"))) {
        set_fly_speed(static_cast<float>(map_ptr->get("vr_fly_speed")));
    }
    if (detail::object_has_property(map_ptr, StringName("vr_vertical_speed"))) {
        set_vertical_speed(static_cast<float>(map_ptr->get("vr_vertical_speed")));
    }
    if (detail::object_has_property(map_ptr, StringName("vr_snap_turn_degrees"))) {
        set_snap_turn_degrees(static_cast<float>(map_ptr->get("vr_snap_turn_degrees")));
    }
    if (detail::object_has_property(map_ptr, StringName("vr_smooth_turn_speed"))) {
        set_smooth_turn_speed_deg(static_cast<float>(map_ptr->get("vr_smooth_turn_speed")));
    }
    if (detail::object_has_property(map_ptr, StringName("vr_turn_mode"))) {
        set_use_snap_turn(static_cast<int32_t>(map_ptr->get("vr_turn_mode")) == 0);
    }
    if (detail::object_has_property(map_ptr, StringName("vr_dominant_hand"))) {
        set_right_hand_dominant(static_cast<int32_t>(map_ptr->get("vr_dominant_hand")) == 1);
    }
}

void IdeamVRSpatialRig3D::_process_locomotion(double p_delta) {
    if (!xr_origin_ || !xr_camera_ || !left_controller_ || !right_controller_) {
        return;
    }

    XRController3D *move_ctrl = right_hand_dominant_ ? left_controller_ : right_controller_;
    XRController3D *turn_ctrl = right_hand_dominant_ ? right_controller_ : left_controller_;

    // 1. Free-fly locomotion along head/camera horizontal orientation
    const Vector2 move_stick = move_ctrl->get_vector2("primary");
    if (move_stick.length_squared() > 0.02f) {
        const Basis cam_basis = xr_camera_->get_global_transform().basis;
        const Vector3 forward = -cam_basis.get_column(2).normalized();
        const Vector3 right = cam_basis.get_column(0).normalized();
        const Vector3 delta_pos = (forward * move_stick.y + right * move_stick.x) * (fly_speed_ * static_cast<float>(p_delta));
        xr_origin_->set_global_position(xr_origin_->get_global_position() + delta_pos);
    }

    // 2. Vertical elevation + Snap/Smooth yaw turning on secondary thumbstick
    const Vector2 turn_stick = turn_ctrl->get_vector2("primary");
    if (std::abs(turn_stick.y) > 0.2f) {
        xr_origin_->set_global_position(
            xr_origin_->get_global_position() + Vector3(0.0f, turn_stick.y * vertical_speed_ * static_cast<float>(p_delta), 0.0f)
        );
    }

    if (use_snap_turn_) {
        if (std::abs(turn_stick.x) > 0.65f && snap_turn_armed_) {
            const float sign = (turn_stick.x > 0.0f) ? -1.0f : 1.0f;
            xr_origin_->rotate_y(Math::deg_to_rad(snap_turn_degrees_ * sign));
            snap_turn_armed_ = false;
        } else if (std::abs(turn_stick.x) < 0.25f) {
            snap_turn_armed_ = true;
        }
    } else if (std::abs(turn_stick.x) > 0.15f) {
        xr_origin_->rotate_y(Math::deg_to_rad(-turn_stick.x * smooth_turn_speed_deg_ * static_cast<float>(p_delta)));
    }

    // 3. Grip Grab-World-to-Move (drag the 3D scene around you)
    const float grip = turn_ctrl->get_float("grip");
    if (grip > 0.65f) {
        const Vector3 hand_pos = turn_ctrl->get_global_position();
        if (!world_grab_active_) {
            world_grab_active_ = true;
            world_grab_anchor_ = hand_pos;
        } else {
            const Vector3 hand_delta = hand_pos - world_grab_anchor_;
            xr_origin_->set_global_position(xr_origin_->get_global_position() - hand_delta);
        }
    } else {
        world_grab_active_ = false;
    }
}

Node3D *IdeamVRSpatialRig3D::_pick_scene_node_3d(const Vector3 &p_origin, const Vector3 &p_dir) const {
    Ref<World3D> world = get_world_3d();
    if (world.is_null()) {
        return nullptr;
    }
    PhysicsDirectSpaceState3D *space = world->get_direct_space_state();
    if (!space) {
        return nullptr;
    }

    Ref<PhysicsRayQueryParameters3D> query = PhysicsRayQueryParameters3D::create(
        p_origin,
        p_origin + p_dir * 50.0f,
        scene_pick_collision_mask_
    );
    query->set_collide_with_areas(false);
    query->set_collide_with_bodies(true);

    const Dictionary hit = space->intersect_ray(query);
    if (hit.is_empty()) {
        return nullptr;
    }
    return Object::cast_to<Node3D>(hit["collider"]);
}

void IdeamVRSpatialRig3D::_process_controller_interaction(
    XRController3D *p_ctrl,
    SpatialPointer3D *p_pointer,
    bool p_is_dominant,
    bool &r_prev_trigger
) {
    if (!p_ctrl || !p_pointer) {
        return;
    }

    const float trigger = p_ctrl->get_float("trigger");
    const bool pressed = trigger > 0.6f;
    const bool just_pressed = pressed && !r_prev_trigger;
    const bool just_released = !pressed && r_prev_trigger;
    r_prev_trigger = pressed;

    // Priority 1: Diegetic 3D UI Panels (Control3D)
    if (p_pointer->is_hitting_ui()) {
        if (just_pressed) {
            p_pointer->press_button(1);
        }
        if (just_released) {
            p_pointer->release_button(1);
        }
        return;
    }

    if (!p_is_dominant) {
        return;
    }

    const Transform3D xf = p_pointer->get_global_transform();
    const Vector3 origin = xf.origin;
    const Vector3 dir = -xf.basis.get_column(2).normalized();

    // Priority 2: Trans-Environment 3D Gizmos (IdeamGizmoSession)
    if (gizmo_session_ && gizmo_session_->handle_spatial_ray(origin, dir, pressed, just_pressed, just_released)) {
        return;
    }

    // Priority 3: 3D Scene Object Selection
    if (just_pressed) {
        if (Node3D *picked = _pick_scene_node_3d(origin, dir)) {
            select_node(picked);
        }
    }
}

void IdeamVRSpatialRig3D::_process(double p_delta) {
    if (!is_inside_tree()) {
        return;
    }
    _process_locomotion(p_delta);

    XRController3D *dom_ctrl = right_hand_dominant_ ? right_controller_ : left_controller_;
    SpatialPointer3D *dom_ptr = right_hand_dominant_ ? right_pointer_ : left_pointer_;
    XRController3D *off_ctrl = right_hand_dominant_ ? left_controller_ : right_controller_;
    SpatialPointer3D *off_ptr = right_hand_dominant_ ? left_pointer_ : right_pointer_;

    _process_controller_interaction(dom_ctrl, dom_ptr, true, prev_dominant_trigger_);
    _process_controller_interaction(off_ctrl, off_ptr, false, prev_offhand_trigger_);
}

void IdeamVRSpatialRig3D::_apply_selection(Node *p_node, Node3D *p_node_3d) {
    selected_node_id_ = p_node_3d ? ObjectID(p_node_3d->get_instance_id()) : ObjectID();

    if (gizmo_session_) {
        gizmo_session_->set_target_node(p_node_3d);
    }
    if (runtime_inspector_) {
        runtime_inspector_->inspect_object(p_node, undo_redo_);
        if (ui_atlas_) {
            ui_atlas_->mark_dirty();
        }
    }
    if (scene_tree_visualizer_) {
        scene_tree_visualizer_->set_selected_node(p_node);
    }

#ifdef TOOLS_ENABLED
    if (Engine::get_singleton() && Engine::get_singleton()->is_editor_hint()) {
        if (EditorInterface *ei = EditorInterface::get_singleton()) {
            if (EditorSelection *sel = ei->get_selection()) {
                sel->clear();
                if (p_node) {
                    sel->add_node(p_node);
                }
            }
        }
    }
#endif

    emit_signal("node_selected", p_node);
}

void IdeamVRSpatialRig3D::select_node(Node3D *p_node) {
    _apply_selection(p_node, p_node);
}

void IdeamVRSpatialRig3D::select_any_node(Node *p_node) {
    _apply_selection(p_node, Object::cast_to<Node3D>(p_node));
}

Node3D *IdeamVRSpatialRig3D::get_selected_node() const {
    if (selected_node_id_.is_valid()) {
        return Object::cast_to<Node3D>(ObjectDB::get_instance(selected_node_id_));
    }
    return nullptr;
}

void IdeamVRSpatialRig3D::_on_coordinator_snapshot_requested() {
    if (IdeamXRSessionCoordinator *coord = IdeamXRSessionCoordinator::get_singleton()) {
        Dictionary ws;
        ws["wrist_visible"] = is_wrist_inspector_visible();
        ws["scene_tree_panel_visible"] = is_scene_tree_panel_visible();
        ws["scene_tree_visualizer_enabled"] = is_scene_tree_visualizer_enabled();
        if (Node3D *sel = get_selected_node()) {
            ws["selected_node_path"] = String(sel->get_path());
        }
        const Transform3D xf = xr_origin_ ? xr_origin_->get_global_transform() : get_global_transform();
        coord->save_editor_vr_snapshot(xf, ws);
    }
}

void IdeamVRSpatialRig3D::_on_coordinator_restored(const Dictionary &p_snapshot) {
    if (!p_snapshot.has("has_snapshot") || !static_cast<bool>(p_snapshot["has_snapshot"])) {
        return;
    }
    if (xr_origin_ && p_snapshot.has("rig_transform")) {
        xr_origin_->set_global_transform(p_snapshot["rig_transform"]);
    }
    if (p_snapshot.has("workspace_state")) {
        const Dictionary ws = p_snapshot["workspace_state"];
        if (ws.has("wrist_visible")) {
            set_wrist_inspector_visible(static_cast<bool>(ws["wrist_visible"]));
        }
        if (ws.has("scene_tree_panel_visible")) {
            set_scene_tree_panel_visible(static_cast<bool>(ws["scene_tree_panel_visible"]));
        }
        if (ws.has("scene_tree_visualizer_enabled")) {
            set_scene_tree_visualizer_enabled(static_cast<bool>(ws["scene_tree_visualizer_enabled"]));
        }
    }
}

void IdeamVRSpatialRig3D::set_control_map(const Ref<Resource> &p_map) {
    control_map_ = p_map;
    _sync_from_control_map();
}

void IdeamVRSpatialRig3D::set_undo_redo(const Ref<IdeamUndoRedo> &p_undo_redo) {
    undo_redo_ = p_undo_redo;
}

void IdeamVRSpatialRig3D::set_fly_speed(float p_speed) {
    fly_speed_ = std::clamp(p_speed, 0.2f, 30.0f);
}

void IdeamVRSpatialRig3D::set_vertical_speed(float p_speed) {
    vertical_speed_ = std::clamp(p_speed, 0.2f, 30.0f);
}

void IdeamVRSpatialRig3D::set_snap_turn_degrees(float p_degrees) {
    snap_turn_degrees_ = std::clamp(p_degrees, 5.0f, 180.0f);
}

void IdeamVRSpatialRig3D::set_smooth_turn_speed_deg(float p_deg_per_sec) {
    smooth_turn_speed_deg_ = std::clamp(p_deg_per_sec, 10.0f, 360.0f);
}

void IdeamVRSpatialRig3D::set_use_snap_turn(bool p_snap) {
    use_snap_turn_ = p_snap;
}

void IdeamVRSpatialRig3D::set_right_hand_dominant(bool p_right) {
    if (right_hand_dominant_ == p_right) {
        return;
    }
    right_hand_dominant_ = p_right;
    _reparent_wrist_panels();
}

void IdeamVRSpatialRig3D::set_wrist_inspector_visible(bool p_visible) {
    if (wrist_inspector_panel_) {
        wrist_inspector_panel_->set_visible(p_visible);
    }
}

bool IdeamVRSpatialRig3D::is_wrist_inspector_visible() const {
    return wrist_inspector_panel_ ? wrist_inspector_panel_->is_visible() : false;
}

void IdeamVRSpatialRig3D::set_target_scene_root(Node *p_root) {
    target_root_id_ = p_root ? ObjectID(p_root->get_instance_id()) : ObjectID();
    if (scene_tree_visualizer_) {
        scene_tree_visualizer_->set_target_root(p_root);
    }
    if (scene_tree_control_) {
        scene_tree_control_->set_target_root(p_root);
        if (ui_atlas_) {
            ui_atlas_->mark_dirty();
        }
    }
}

Node *IdeamVRSpatialRig3D::get_target_scene_root() const {
    if (scene_tree_visualizer_) {
        if (Node *vis_root = scene_tree_visualizer_->get_target_root()) {
            return vis_root;
        }
    }
    if (target_root_id_.is_valid()) {
        return Object::cast_to<Node>(ObjectDB::get_instance(target_root_id_));
    }
    return nullptr;
}

void IdeamVRSpatialRig3D::set_scene_tree_visualizer_enabled(bool p_enabled) {
    if (scene_tree_visualizer_) {
        scene_tree_visualizer_->set_visualizer_enabled(p_enabled);
    }
}

bool IdeamVRSpatialRig3D::is_scene_tree_visualizer_enabled() const {
    return scene_tree_visualizer_ ? scene_tree_visualizer_->is_visualizer_enabled() : false;
}

void IdeamVRSpatialRig3D::set_scene_tree_panel_visible(bool p_visible) {
    if (scene_tree_panel_) {
        scene_tree_panel_->set_visible(p_visible);
    }
}

bool IdeamVRSpatialRig3D::is_scene_tree_panel_visible() const {
    return scene_tree_panel_ ? scene_tree_panel_->is_visible() : false;
}

void IdeamVRSpatialRig3D::_on_tree_panel_node_selected(Node *p_node) {
    select_any_node(p_node);
}

void IdeamVRSpatialRig3D::_on_tree_visualizer_toggled(bool p_enabled) {
    set_scene_tree_visualizer_enabled(p_enabled);
}

void IdeamVRSpatialRig3D::_on_tree_visualizer_xray_toggled(bool p_xray) {
    if (scene_tree_visualizer_) {
        scene_tree_visualizer_->set_xray_no_depth_test(p_xray);
    }
}

} // namespace ideam::godot_ext
