#include "godot/cinematography/layered_camera_rig_3d.h"

#include "core/cinematography/cinematography_ops.h"
#include "godot/cinematography/data_oriented_cinematography.h"
#include "godot/cinematography/shadow_node_3d.h"

#include <godot_cpp/classes/xr_interface.hpp>
#include <godot_cpp/classes/xr_origin3d.hpp>
#include <godot_cpp/classes/xr_server.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/quaternion.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <algorithm>

namespace ideam::godot_ext {

namespace {

inline void write_v3(const godot::Vector3 &p_v, float r_out[3]) noexcept {
    r_out[0] = static_cast<float>(p_v.x);
    r_out[1] = static_cast<float>(p_v.y);
    r_out[2] = static_cast<float>(p_v.z);
}

inline void write_q(const godot::Quaternion &p_q, float r_out[4]) noexcept {
    const godot::Quaternion q = p_q.normalized();
    r_out[0] = static_cast<float>(q.x);
    r_out[1] = static_cast<float>(q.y);
    r_out[2] = static_cast<float>(q.z);
    r_out[3] = static_cast<float>(q.w);
}

} // namespace

void LayeredCameraRig3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &LayeredCameraRig3D::set_enabled);
    ClassDB::bind_method(D_METHOD("is_enabled"), &LayeredCameraRig3D::is_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");

    ClassDB::bind_method(D_METHOD("set_layer_role", "role"), &LayeredCameraRig3D::set_layer_role);
    ClassDB::bind_method(D_METHOD("get_layer_role"), &LayeredCameraRig3D::get_layer_role);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "layer_role", PROPERTY_HINT_ENUM, "Portal:0,Skybox 3D:1,Viewmodel Overlay:2,PiP Monitor:3,Custom:4"), "set_layer_role", "get_layer_role");

    ClassDB::bind_method(D_METHOD("set_process_phase", "phase"), &LayeredCameraRig3D::set_process_phase);
    ClassDB::bind_method(D_METHOD("get_process_phase"), &LayeredCameraRig3D::get_process_phase);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "process_phase", PROPERTY_HINT_ENUM, "Idle:0,Physics:1,Manual:2"), "set_process_phase", "get_process_phase");

    ADD_GROUP("Source & Anchors", "");
    ClassDB::bind_method(D_METHOD("set_source_camera_path", "path"), &LayeredCameraRig3D::set_source_camera_path);
    ClassDB::bind_method(D_METHOD("get_source_camera_path"), &LayeredCameraRig3D::get_source_camera_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "source_camera_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Camera3D"), "set_source_camera_path", "get_source_camera_path");

    ClassDB::bind_method(D_METHOD("set_shadow_node_path", "path"), &LayeredCameraRig3D::set_shadow_node_path);
    ClassDB::bind_method(D_METHOD("get_shadow_node_path"), &LayeredCameraRig3D::get_shadow_node_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "shadow_node_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "ShadowNode3D"), "set_shadow_node_path", "get_shadow_node_path");

    ClassDB::bind_method(D_METHOD("set_source_anchor_path", "path"), &LayeredCameraRig3D::set_source_anchor_path);
    ClassDB::bind_method(D_METHOD("get_source_anchor_path"), &LayeredCameraRig3D::get_source_anchor_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "source_anchor_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"), "set_source_anchor_path", "get_source_anchor_path");

    ClassDB::bind_method(D_METHOD("set_target_anchor_path", "path"), &LayeredCameraRig3D::set_target_anchor_path);
    ClassDB::bind_method(D_METHOD("get_target_anchor_path"), &LayeredCameraRig3D::get_target_anchor_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "target_anchor_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"), "set_target_anchor_path", "get_target_anchor_path");

    ADD_GROUP("Transform Shadowing", "");
    ClassDB::bind_method(D_METHOD("set_space_mode", "mode"), &LayeredCameraRig3D::set_space_mode);
    ClassDB::bind_method(D_METHOD("get_space_mode"), &LayeredCameraRig3D::get_space_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "space_mode", PROPERTY_HINT_ENUM, "Global:0,Local:1,Anchor Relative:2,Portal Relative:3"), "set_space_mode", "get_space_mode");

    ClassDB::bind_method(D_METHOD("set_apply_order", "order"), &LayeredCameraRig3D::set_apply_order);
    ClassDB::bind_method(D_METHOD("get_apply_order"), &LayeredCameraRig3D::get_apply_order);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "apply_order", PROPERTY_HINT_ENUM, "Scale Then Offset:0,Offset Then Scale:1"), "set_apply_order", "get_apply_order");

    ClassDB::bind_method(D_METHOD("set_position_scalar", "scalar"), &LayeredCameraRig3D::set_position_scalar);
    ClassDB::bind_method(D_METHOD("get_position_scalar"), &LayeredCameraRig3D::get_position_scalar);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "position_scalar"), "set_position_scalar", "get_position_scalar");

    ClassDB::bind_method(D_METHOD("set_position_offset", "offset"), &LayeredCameraRig3D::set_position_offset);
    ClassDB::bind_method(D_METHOD("get_position_offset"), &LayeredCameraRig3D::get_position_offset);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "position_offset"), "set_position_offset", "get_position_offset");

    ClassDB::bind_method(D_METHOD("set_rotation_scalar", "scalar"), &LayeredCameraRig3D::set_rotation_scalar);
    ClassDB::bind_method(D_METHOD("get_rotation_scalar"), &LayeredCameraRig3D::get_rotation_scalar);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "rotation_scalar"), "set_rotation_scalar", "get_rotation_scalar");

    ClassDB::bind_method(D_METHOD("set_rotation_offset", "offset_deg"), &LayeredCameraRig3D::set_rotation_offset);
    ClassDB::bind_method(D_METHOD("get_rotation_offset"), &LayeredCameraRig3D::get_rotation_offset);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "rotation_offset"), "set_rotation_offset", "get_rotation_offset");

    ClassDB::bind_method(D_METHOD("set_scale_scalar", "scalar"), &LayeredCameraRig3D::set_scale_scalar);
    ClassDB::bind_method(D_METHOD("get_scale_scalar"), &LayeredCameraRig3D::get_scale_scalar);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "scale_scalar"), "set_scale_scalar", "get_scale_scalar");

    ClassDB::bind_method(D_METHOD("set_scale_offset", "offset"), &LayeredCameraRig3D::set_scale_offset);
    ClassDB::bind_method(D_METHOD("get_scale_offset"), &LayeredCameraRig3D::get_scale_offset);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "scale_offset"), "set_scale_offset", "get_scale_offset");

    ClassDB::bind_method(D_METHOD("set_damping_speed", "speed"), &LayeredCameraRig3D::set_damping_speed);
    ClassDB::bind_method(D_METHOD("get_damping_speed"), &LayeredCameraRig3D::get_damping_speed);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "damping_speed", PROPERTY_HINT_RANGE, "0.0,60.0,0.1,or_greater"), "set_damping_speed", "get_damping_speed");

    ADD_GROUP("Optical & Layer Controls", "");
    ClassDB::bind_method(D_METHOD("set_lens_profile", "profile"), &LayeredCameraRig3D::set_lens_profile);
    ClassDB::bind_method(D_METHOD("get_lens_profile"), &LayeredCameraRig3D::get_lens_profile);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "lens_profile", PROPERTY_HINT_RESOURCE_TYPE, "CameraLensProfileResource"), "set_lens_profile", "get_lens_profile");

    ClassDB::bind_method(D_METHOD("set_render_cull_mask", "mask"), &LayeredCameraRig3D::set_render_cull_mask);
    ClassDB::bind_method(D_METHOD("get_render_cull_mask"), &LayeredCameraRig3D::get_render_cull_mask);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "render_cull_mask", PROPERTY_HINT_LAYERS_3D_RENDER), "set_render_cull_mask", "get_render_cull_mask");

    ClassDB::bind_method(D_METHOD("set_use_render_cull_mask_override", "enable"), &LayeredCameraRig3D::set_use_render_cull_mask_override);
    ClassDB::bind_method(D_METHOD("get_use_render_cull_mask_override"), &LayeredCameraRig3D::get_use_render_cull_mask_override);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_render_cull_mask_override"), "set_use_render_cull_mask_override", "get_use_render_cull_mask_override");

    ClassDB::bind_method(D_METHOD("set_fov_override", "fov"), &LayeredCameraRig3D::set_fov_override);
    ClassDB::bind_method(D_METHOD("get_fov_override"), &LayeredCameraRig3D::get_fov_override);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fov_override", PROPERTY_HINT_RANGE, "0.0,179.0,0.1"), "set_fov_override", "get_fov_override");

    ClassDB::bind_method(D_METHOD("set_near_override", "near_plane"), &LayeredCameraRig3D::set_near_override);
    ClassDB::bind_method(D_METHOD("get_near_override"), &LayeredCameraRig3D::get_near_override);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "near_override", PROPERTY_HINT_RANGE, "0.0,100.0,0.001,or_greater"), "set_near_override", "get_near_override");

    ClassDB::bind_method(D_METHOD("set_far_override", "far_plane"), &LayeredCameraRig3D::set_far_override);
    ClassDB::bind_method(D_METHOD("get_far_override"), &LayeredCameraRig3D::get_far_override);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "far_override", PROPERTY_HINT_RANGE, "0.0,100000.0,0.1,or_greater"), "set_far_override", "get_far_override");

    ADD_GROUP("SubViewports & Cameras", "");
    ClassDB::bind_method(D_METHOD("set_manage_subviewports", "manage"), &LayeredCameraRig3D::set_manage_subviewports);
    ClassDB::bind_method(D_METHOD("get_manage_subviewports"), &LayeredCameraRig3D::get_manage_subviewports);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "manage_subviewports"), "set_manage_subviewports", "get_manage_subviewports");

    ClassDB::bind_method(D_METHOD("set_viewport_size_scale", "scale"), &LayeredCameraRig3D::set_viewport_size_scale);
    ClassDB::bind_method(D_METHOD("get_viewport_size_scale"), &LayeredCameraRig3D::get_viewport_size_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "viewport_size_scale", PROPERTY_HINT_RANGE, "0.1,2.0,0.05"), "set_viewport_size_scale", "get_viewport_size_scale");

    ClassDB::bind_method(D_METHOD("set_fixed_viewport_size", "size"), &LayeredCameraRig3D::set_fixed_viewport_size);
    ClassDB::bind_method(D_METHOD("get_fixed_viewport_size"), &LayeredCameraRig3D::get_fixed_viewport_size);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR2I, "fixed_viewport_size"), "set_fixed_viewport_size", "get_fixed_viewport_size");

    ClassDB::bind_method(D_METHOD("set_transparent_bg", "transparent"), &LayeredCameraRig3D::set_transparent_bg);
    ClassDB::bind_method(D_METHOD("get_transparent_bg"), &LayeredCameraRig3D::get_transparent_bg);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "transparent_bg"), "set_transparent_bg", "get_transparent_bg");

    ClassDB::bind_method(D_METHOD("set_own_world_3d", "own"), &LayeredCameraRig3D::set_own_world_3d);
    ClassDB::bind_method(D_METHOD("get_own_world_3d"), &LayeredCameraRig3D::get_own_world_3d);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "own_world_3d"), "set_own_world_3d", "get_own_world_3d");

    ClassDB::bind_method(D_METHOD("set_msaa_3d", "msaa"), &LayeredCameraRig3D::set_msaa_3d);
    ClassDB::bind_method(D_METHOD("get_msaa_3d"), &LayeredCameraRig3D::get_msaa_3d);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "msaa_3d", PROPERTY_HINT_ENUM, "Disabled:0,2x:1,4x:2,8x:3"), "set_msaa_3d", "get_msaa_3d");

    ClassDB::bind_method(D_METHOD("set_target_camera_path", "path"), &LayeredCameraRig3D::set_target_camera_path);
    ClassDB::bind_method(D_METHOD("get_target_camera_path"), &LayeredCameraRig3D::get_target_camera_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "target_camera_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Camera3D"), "set_target_camera_path", "get_target_camera_path");

    ClassDB::bind_method(D_METHOD("set_left_camera_path", "path"), &LayeredCameraRig3D::set_left_camera_path);
    ClassDB::bind_method(D_METHOD("get_left_camera_path"), &LayeredCameraRig3D::get_left_camera_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "left_camera_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Camera3D"), "set_left_camera_path", "get_left_camera_path");

    ClassDB::bind_method(D_METHOD("set_right_camera_path", "path"), &LayeredCameraRig3D::set_right_camera_path);
    ClassDB::bind_method(D_METHOD("get_right_camera_path"), &LayeredCameraRig3D::get_right_camera_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "right_camera_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Camera3D"), "set_right_camera_path", "get_right_camera_path");

    ADD_GROUP("XR Stereo", "xr_");
    ClassDB::bind_method(D_METHOD("set_xr_origin_path", "path"), &LayeredCameraRig3D::set_xr_origin_path);
    ClassDB::bind_method(D_METHOD("get_xr_origin_path"), &LayeredCameraRig3D::get_xr_origin_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "xr_origin_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "XROrigin3D"), "set_xr_origin_path", "get_xr_origin_path");

    ClassDB::bind_method(D_METHOD("set_xr_stereo_mode", "mode"), &LayeredCameraRig3D::set_xr_stereo_mode);
    ClassDB::bind_method(D_METHOD("get_xr_stereo_mode"), &LayeredCameraRig3D::get_xr_stereo_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "xr_stereo_mode", PROPERTY_HINT_ENUM, "Auto Detect XR:0,Force Mono:1,Force Dual-Eye Stereo:2"), "set_xr_stereo_mode", "get_xr_stereo_mode");

    ClassDB::bind_method(D_METHOD("set_xr_ipd_scale_mode", "mode"), &LayeredCameraRig3D::set_xr_ipd_scale_mode);
    ClassDB::bind_method(D_METHOD("get_xr_ipd_scale_mode"), &LayeredCameraRig3D::get_xr_ipd_scale_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "xr_ipd_scale_mode", PROPERTY_HINT_ENUM, "Match Position Scalar:0,Unity World Scale:1,Custom Scale:2"), "set_xr_ipd_scale_mode", "get_xr_ipd_scale_mode");

    ClassDB::bind_method(D_METHOD("set_xr_custom_ipd_scale", "scale"), &LayeredCameraRig3D::set_xr_custom_ipd_scale);
    ClassDB::bind_method(D_METHOD("get_xr_custom_ipd_scale"), &LayeredCameraRig3D::get_xr_custom_ipd_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "xr_custom_ipd_scale", PROPERTY_HINT_RANGE, "0.0,10.0,0.01,or_greater"), "set_xr_custom_ipd_scale", "get_xr_custom_ipd_scale");

    ClassDB::bind_method(D_METHOD("set_sync_xr_asymmetric_frustum", "sync"), &LayeredCameraRig3D::set_sync_xr_asymmetric_frustum);
    ClassDB::bind_method(D_METHOD("get_sync_xr_asymmetric_frustum"), &LayeredCameraRig3D::get_sync_xr_asymmetric_frustum);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "sync_xr_asymmetric_frustum"), "set_sync_xr_asymmetric_frustum", "get_sync_xr_asymmetric_frustum");

    ADD_GROUP("Portal Clipping", "");
    ClassDB::bind_method(D_METHOD("set_enable_portal_clip_plane", "enable"), &LayeredCameraRig3D::set_enable_portal_clip_plane);
    ClassDB::bind_method(D_METHOD("get_enable_portal_clip_plane"), &LayeredCameraRig3D::get_enable_portal_clip_plane);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enable_portal_clip_plane"), "set_enable_portal_clip_plane", "get_enable_portal_clip_plane");

    ClassDB::bind_method(D_METHOD("set_portal_clip_plane_bias", "bias"), &LayeredCameraRig3D::set_portal_clip_plane_bias);
    ClassDB::bind_method(D_METHOD("get_portal_clip_plane_bias"), &LayeredCameraRig3D::get_portal_clip_plane_bias);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "portal_clip_plane_bias", PROPERTY_HINT_RANGE, "-1.0,1.0,0.001"), "set_portal_clip_plane_bias", "get_portal_clip_plane_bias");

    ClassDB::bind_method(D_METHOD("sync_now", "delta"), &LayeredCameraRig3D::sync_now, DEFVAL(0.0f));
    ClassDB::bind_method(D_METHOD("is_xr_stereo_active"), &LayeredCameraRig3D::is_xr_stereo_active);
    ClassDB::bind_method(D_METHOD("get_active_eye_count"), &LayeredCameraRig3D::get_active_eye_count);
    ClassDB::bind_method(D_METHOD("get_primary_camera"), &LayeredCameraRig3D::get_primary_camera);
    ClassDB::bind_method(D_METHOD("get_left_eye_camera"), &LayeredCameraRig3D::get_left_eye_camera);
    ClassDB::bind_method(D_METHOD("get_right_eye_camera"), &LayeredCameraRig3D::get_right_eye_camera);
    ClassDB::bind_method(D_METHOD("get_left_eye_viewport"), &LayeredCameraRig3D::get_left_eye_viewport);
    ClassDB::bind_method(D_METHOD("get_right_eye_viewport"), &LayeredCameraRig3D::get_right_eye_viewport);
    ClassDB::bind_method(D_METHOD("get_left_eye_texture"), &LayeredCameraRig3D::get_left_eye_texture);
    ClassDB::bind_method(D_METHOD("get_right_eye_texture"), &LayeredCameraRig3D::get_right_eye_texture);
    ClassDB::bind_method(D_METHOD("get_portal_clip_plane_world"), &LayeredCameraRig3D::get_portal_clip_plane_world);
    ClassDB::bind_method(D_METHOD("get_oblique_projection", "eye_index"), &LayeredCameraRig3D::get_oblique_projection, DEFVAL(0));
    ClassDB::bind_method(D_METHOD("apply_to_portal_material", "material"), &LayeredCameraRig3D::apply_to_portal_material);
    ClassDB::bind_method(D_METHOD("apply_portal_preset"), &LayeredCameraRig3D::apply_portal_preset);
    ClassDB::bind_method(D_METHOD("apply_skybox_3d_preset", "skybox_scale", "skybox_layer_mask"), &LayeredCameraRig3D::apply_skybox_3d_preset, DEFVAL(0.0625f), DEFVAL(1u << 19));
    ClassDB::bind_method(D_METHOD("apply_viewmodel_overlay_preset", "viewmodel_layer_mask"), &LayeredCameraRig3D::apply_viewmodel_overlay_preset, DEFVAL(1u << 18));

    ADD_SIGNAL(MethodInfo("layered_cameras_synced", PropertyInfo(Variant::BOOL, "xr_stereo_active")));
    ADD_SIGNAL(MethodInfo("xr_stereo_mode_changed", PropertyInfo(Variant::BOOL, "xr_stereo_active")));

    BIND_ENUM_CONSTANT(ROLE_PORTAL);
    BIND_ENUM_CONSTANT(ROLE_SKYBOX_3D);
    BIND_ENUM_CONSTANT(ROLE_VIEWMODEL_OVERLAY);
    BIND_ENUM_CONSTANT(ROLE_PIP_MONITOR);
    BIND_ENUM_CONSTANT(ROLE_CUSTOM);

    BIND_ENUM_CONSTANT(XR_STEREO_AUTO);
    BIND_ENUM_CONSTANT(XR_STEREO_FORCE_MONO);
    BIND_ENUM_CONSTANT(XR_STEREO_FORCE_DUAL_EYE);

    BIND_ENUM_CONSTANT(SPACE_GLOBAL);
    BIND_ENUM_CONSTANT(SPACE_LOCAL);
    BIND_ENUM_CONSTANT(SPACE_ANCHOR_RELATIVE);
    BIND_ENUM_CONSTANT(SPACE_PORTAL_RELATIVE);

    BIND_ENUM_CONSTANT(ORDER_SCALE_THEN_OFFSET);
    BIND_ENUM_CONSTANT(ORDER_OFFSET_THEN_SCALE);

    BIND_ENUM_CONSTANT(PHASE_IDLE);
    BIND_ENUM_CONSTANT(PHASE_PHYSICS);
    BIND_ENUM_CONSTANT(PHASE_MANUAL);

    BIND_ENUM_CONSTANT(IPD_MATCH_POSITION_SCALAR);
    BIND_ENUM_CONSTANT(IPD_UNITY_WORLD_SCALE);
    BIND_ENUM_CONSTANT(IPD_CUSTOM_SCALE);
}

void LayeredCameraRig3D::_enter_tree() {
    if (DataOrientedCinematography *coord = DataOrientedCinematography::get_active_coordinator()) {
        coord->register_layered_rig(this);
    }
    _update_process_flags();
}

void LayeredCameraRig3D::_exit_tree() {
    if (DataOrientedCinematography *coord = DataOrientedCinematography::get_active_coordinator()) {
        coord->unregister_layered_rig(this);
    }
    coordinator_managed_ = false;
}

void LayeredCameraRig3D::_ready() {
    _ensure_managed_cameras(is_xr_stereo_active());
    _update_process_flags();
}

void LayeredCameraRig3D::_process(double p_delta) {
    if (!enabled_ || coordinator_managed_ || process_phase_ != PHASE_IDLE) {
        return;
    }
    sync_now(static_cast<float>(p_delta));
}

void LayeredCameraRig3D::_physics_process(double p_delta) {
    if (!enabled_ || coordinator_managed_ || process_phase_ != PHASE_PHYSICS) {
        return;
    }
    sync_now(static_cast<float>(p_delta));
}

void LayeredCameraRig3D::_update_process_flags() {
    if (!is_inside_tree()) {
        return;
    }
    const bool active = enabled_ && !coordinator_managed_;
    set_process(active && process_phase_ == PHASE_IDLE);
    set_physics_process(active && process_phase_ == PHASE_PHYSICS);
}

void LayeredCameraRig3D::set_enabled(bool p_enabled) {
    enabled_ = p_enabled;
    _update_process_flags();
}

void LayeredCameraRig3D::set_layer_role(int32_t p_role) { layer_role_ = std::clamp<int32_t>(p_role, 0, 4); }
void LayeredCameraRig3D::set_process_phase(int32_t p_phase) {
    process_phase_ = std::clamp<int32_t>(p_phase, 0, 2);
    _update_process_flags();
}

void LayeredCameraRig3D::set_source_camera_path(const godot::NodePath &p_path) { source_camera_path_ = p_path; }
void LayeredCameraRig3D::set_shadow_node_path(const godot::NodePath &p_path) { shadow_node_path_ = p_path; }
void LayeredCameraRig3D::set_source_anchor_path(const godot::NodePath &p_path) { source_anchor_path_ = p_path; }
void LayeredCameraRig3D::set_target_anchor_path(const godot::NodePath &p_path) { target_anchor_path_ = p_path; }
void LayeredCameraRig3D::set_xr_origin_path(const godot::NodePath &p_path) { xr_origin_path_ = p_path; }

void LayeredCameraRig3D::set_space_mode(int32_t p_mode) { space_mode_ = std::clamp<int32_t>(p_mode, 0, 3); }
void LayeredCameraRig3D::set_apply_order(int32_t p_order) { apply_order_ = std::clamp<int32_t>(p_order, 0, 1); }
void LayeredCameraRig3D::set_position_scalar(const godot::Vector3 &p_scalar) { position_scalar_ = p_scalar; }
void LayeredCameraRig3D::set_position_offset(const godot::Vector3 &p_offset) { position_offset_ = p_offset; }
void LayeredCameraRig3D::set_rotation_scalar(const godot::Vector3 &p_scalar) { rotation_scalar_ = p_scalar; }
void LayeredCameraRig3D::set_rotation_offset(const godot::Vector3 &p_offset_deg) { rotation_offset_ = p_offset_deg; }
void LayeredCameraRig3D::set_scale_scalar(const godot::Vector3 &p_scalar) { scale_scalar_ = p_scalar; }
void LayeredCameraRig3D::set_scale_offset(const godot::Vector3 &p_offset) { scale_offset_ = p_offset; }
void LayeredCameraRig3D::set_damping_speed(float p_speed) { damping_speed_ = std::max(0.0f, p_speed); }

void LayeredCameraRig3D::set_lens_profile(const godot::Ref<CameraLensProfileResource> &p_profile) { lens_profile_ = p_profile; }
void LayeredCameraRig3D::set_render_cull_mask(uint32_t p_mask) { render_cull_mask_ = p_mask; }
void LayeredCameraRig3D::set_use_render_cull_mask_override(bool p_enable) { use_render_cull_mask_override_ = p_enable; }
void LayeredCameraRig3D::set_fov_override(float p_fov) { fov_override_ = (p_fov <= 0.0f) ? 0.0f : std::clamp(p_fov, 1.0f, 179.0f); }
void LayeredCameraRig3D::set_near_override(float p_near) { near_override_ = std::max(0.0f, p_near); }
void LayeredCameraRig3D::set_far_override(float p_far) { far_override_ = std::max(0.0f, p_far); }

void LayeredCameraRig3D::set_manage_subviewports(bool p_manage) { manage_subviewports_ = p_manage; }
void LayeredCameraRig3D::set_viewport_size_scale(float p_scale) { viewport_size_scale_ = std::clamp(p_scale, 0.1f, 2.0f); }
void LayeredCameraRig3D::set_fixed_viewport_size(const godot::Vector2i &p_size) { fixed_viewport_size_ = p_size; }
void LayeredCameraRig3D::set_transparent_bg(bool p_transparent) { transparent_bg_ = p_transparent; }
void LayeredCameraRig3D::set_own_world_3d(bool p_own) { own_world_3d_ = p_own; }
void LayeredCameraRig3D::set_msaa_3d(int32_t p_msaa) { msaa_3d_ = std::clamp<int32_t>(p_msaa, 0, 3); }

void LayeredCameraRig3D::set_target_camera_path(const godot::NodePath &p_path) { target_camera_path_ = p_path; }
void LayeredCameraRig3D::set_left_camera_path(const godot::NodePath &p_path) { left_camera_path_ = p_path; }
void LayeredCameraRig3D::set_right_camera_path(const godot::NodePath &p_path) { right_camera_path_ = p_path; }

void LayeredCameraRig3D::set_xr_stereo_mode(int32_t p_mode) { xr_stereo_mode_ = std::clamp<int32_t>(p_mode, 0, 2); }
void LayeredCameraRig3D::set_xr_ipd_scale_mode(int32_t p_mode) { xr_ipd_scale_mode_ = std::clamp<int32_t>(p_mode, 0, 2); }
void LayeredCameraRig3D::set_xr_custom_ipd_scale(float p_scale) { xr_custom_ipd_scale_ = std::max(0.0f, p_scale); }
void LayeredCameraRig3D::set_sync_xr_asymmetric_frustum(bool p_sync) { sync_xr_asymmetric_frustum_ = p_sync; }

void LayeredCameraRig3D::set_enable_portal_clip_plane(bool p_enable) { enable_portal_clip_plane_ = p_enable; }
void LayeredCameraRig3D::set_portal_clip_plane_bias(float p_bias) { portal_clip_plane_bias_ = p_bias; }

void LayeredCameraRig3D::set_coordinator_managed(bool p_managed) {
    coordinator_managed_ = p_managed;
    _update_process_flags();
}

godot::Node3D *LayeredCameraRig3D::_resolve_node3d(const godot::NodePath &p_path) const {
    if (p_path.is_empty() || !is_inside_tree()) {
        return nullptr;
    }
    return godot::Object::cast_to<godot::Node3D>(get_node_or_null(p_path));
}

godot::Camera3D *LayeredCameraRig3D::_resolve_source_camera() const {
    if (!source_camera_path_.is_empty() && is_inside_tree()) {
        if (auto *cam = godot::Object::cast_to<godot::Camera3D>(get_node_or_null(source_camera_path_))) {
            return cam;
        }
    }
    if (is_inside_tree()) {
        if (godot::Viewport *vp = get_viewport()) {
            return vp->get_camera_3d();
        }
    }
    return nullptr;
}

bool LayeredCameraRig3D::is_xr_stereo_active() const {
    if (xr_stereo_mode_ == XR_STEREO_FORCE_MONO) {
        return false;
    }
    if (xr_stereo_mode_ == XR_STEREO_FORCE_DUAL_EYE) {
        return true;
    }
    if (godot::XRServer *xrs = godot::XRServer::get_singleton()) {
        const godot::Ref<godot::XRInterface> xr_iface = xrs->get_primary_interface();
        if (xr_iface.is_valid() && xr_iface->is_initialized() && xr_iface->get_view_count() >= 2) {
            return true;
        }
    }
    return false;
}

godot::Vector2i LayeredCameraRig3D::_compute_target_viewport_size() const {
    if (fixed_viewport_size_.x > 0 && fixed_viewport_size_.y > 0) {
        return fixed_viewport_size_;
    }
    godot::Vector2 base_size(512.0f, 512.0f);
    if (is_xr_stereo_active()) {
        if (godot::XRServer *xrs = godot::XRServer::get_singleton()) {
            const godot::Ref<godot::XRInterface> xr_iface = xrs->get_primary_interface();
            if (xr_iface.is_valid() && xr_iface->is_initialized()) {
                const godot::Vector2 rt = xr_iface->get_render_target_size();
                if (rt.x >= 16.0f && rt.y >= 16.0f) {
                    base_size = rt;
                }
            }
        }
    } else if (is_inside_tree()) {
        if (godot::Viewport *vp = get_viewport()) {
            const godot::Rect2 r = vp->get_visible_rect();
            if (r.size.x >= 16.0f && r.size.y >= 16.0f) {
                base_size = r.size;
            }
        }
    }
    return godot::Vector2i(
        std::max(16, static_cast<int32_t>(base_size.x * viewport_size_scale_)),
        std::max(16, static_cast<int32_t>(base_size.y * viewport_size_scale_))
    );
}

void LayeredCameraRig3D::_configure_viewport(godot::SubViewport *p_vp, const godot::Vector2i &p_size) const {
    if (!p_vp) {
        return;
    }
    if (p_vp->get_size() != p_size) {
        p_vp->set_size(p_size);
    }
    p_vp->set_transparent_background(transparent_bg_);
    p_vp->set_use_own_world_3d(own_world_3d_);
    p_vp->set_msaa_3d(static_cast<godot::Viewport::MSAA>(msaa_3d_));
    p_vp->set_update_mode(godot::SubViewport::UPDATE_ALWAYS);
}

void LayeredCameraRig3D::_ensure_managed_cameras(bool p_stereo) {
    if (!manage_subviewports_ || !is_inside_tree()) {
        return;
    }
    const godot::Vector2i vp_size = _compute_target_viewport_size();

    auto ensure_pair = [&](
        const char *p_vp_name,
        const char *p_cam_name,
        godot::ObjectID &r_vp_id,
        godot::ObjectID &r_cam_id,
        bool p_active
    ) {
        auto *vp = r_vp_id.is_valid()
            ? godot::Object::cast_to<godot::SubViewport>(godot::ObjectDB::get_instance(r_vp_id))
            : nullptr;
        if (!vp && p_active) {
            vp = godot::Object::cast_to<godot::SubViewport>(get_node_or_null(p_vp_name));
            if (!vp) {
                vp = memnew(godot::SubViewport);
                vp->set_name(p_vp_name);
                add_child(vp);
                vp->set_owner(nullptr);
            }
            r_vp_id = godot::ObjectID(vp->get_instance_id());
        }
        if (!vp) {
            return;
        }
        if (!p_active) {
            vp->set_update_mode(godot::SubViewport::UPDATE_DISABLED);
            return;
        }
        _configure_viewport(vp, vp_size);

        auto *cam = r_cam_id.is_valid()
            ? godot::Object::cast_to<godot::Camera3D>(godot::ObjectDB::get_instance(r_cam_id))
            : nullptr;
        if (!cam) {
            cam = godot::Object::cast_to<godot::Camera3D>(vp->get_node_or_null(p_cam_name));
            if (!cam) {
                cam = memnew(godot::Camera3D);
                cam->set_name(p_cam_name);
                vp->add_child(cam);
                cam->set_owner(nullptr);
            }
            r_cam_id = godot::ObjectID(cam->get_instance_id());
        }
        cam->set_current(true);
    };

    ensure_pair("MonoSubViewport", "MonoCamera3D", mono_viewport_id_, mono_camera_id_, !p_stereo && target_camera_path_.is_empty());
    ensure_pair("LeftEyeSubViewport", "LeftEyeCamera3D", left_viewport_id_, left_camera_id_, p_stereo && left_camera_path_.is_empty());
    ensure_pair("RightEyeSubViewport", "RightEyeCamera3D", right_viewport_id_, right_camera_id_, p_stereo && right_camera_path_.is_empty());
}

core::ShadowTransformConfigPOD LayeredCameraRig3D::_build_shadow_config_pod() const {
    if (!shadow_node_path_.is_empty() && is_inside_tree()) {
        if (auto *sh = godot::Object::cast_to<ShadowNode3D>(get_node_or_null(shadow_node_path_))) {
            return sh->build_config_pod();
        }
    }

    core::ShadowTransformConfigPOD cfg{};
    write_v3(position_scalar_, cfg.position_scalar);
    write_v3(position_offset_, cfg.position_offset);
    write_v3(rotation_scalar_, cfg.rotation_scalar);
    write_v3(rotation_offset_ * core::kCinematographyDeg2Rad, cfg.rotation_offset_rad);
    write_v3(scale_scalar_, cfg.scale_scalar);
    write_v3(scale_offset_, cfg.scale_offset);

    cfg.damping_speed    = damping_speed_;
    cfg.custom_ipd_scale = xr_custom_ipd_scale_;
    cfg.portal_clip_bias = portal_clip_plane_bias_;
    cfg.space_mode       = static_cast<uint8_t>(space_mode_);
    cfg.apply_order      = static_cast<uint8_t>(apply_order_);
    cfg.ipd_scale_mode   = static_cast<uint8_t>(xr_ipd_scale_mode_);
    cfg.sync_flags       =
        core::shadow_sync_flags::ENABLED |
        core::shadow_sync_flags::POSITION |
        core::shadow_sync_flags::ROTATION |
        core::shadow_sync_flags::SCALE |
        ((space_mode_ == SPACE_PORTAL_RELATIVE) ? core::shadow_sync_flags::PORTAL_FLIP_180 : 0u);

    if (godot::Node3D *src_anchor = _resolve_node3d(source_anchor_path_)) {
        const godot::Transform3D xf = src_anchor->get_global_transform();
        write_v3(xf.origin, cfg.source_anchor_pos);
        write_q(xf.basis.get_rotation_quaternion(), cfg.source_anchor_quat);
        write_v3(xf.basis.get_scale(), cfg.source_anchor_scale);
    }
    if (godot::Node3D *dst_anchor = _resolve_node3d(target_anchor_path_)) {
        const godot::Transform3D xf = dst_anchor->get_global_transform();
        write_v3(xf.origin, cfg.target_anchor_pos);
        write_q(xf.basis.get_rotation_quaternion(), cfg.target_anchor_quat);
        write_v3(xf.basis.get_scale(), cfg.target_anchor_scale);
    }

    return cfg;
}

void LayeredCameraRig3D::_apply_optical_settings(godot::Camera3D *p_cam, godot::Camera3D *p_src) const {
    if (!p_cam) {
        return;
    }
    if (lens_profile_.is_valid()) {
        lens_profile_->apply_to_camera(p_cam, p_src);
    } else if (p_src) {
        p_cam->set_projection(p_src->get_projection());
        p_cam->set_fov(p_src->get_fov());
        p_cam->set_size(p_src->get_size());
        p_cam->set_near(p_src->get_near());
        p_cam->set_far(p_src->get_far());
        p_cam->set_environment(p_src->get_environment());
    }

    if (use_render_cull_mask_override_) {
        p_cam->set_cull_mask(render_cull_mask_);
    }
    if (fov_override_ > 0.0f) {
        p_cam->set_fov(fov_override_);
    }
    if (near_override_ > 0.0f) {
        p_cam->set_near(near_override_);
    }
    if (far_override_ > 0.0f) {
        p_cam->set_far(std::max(p_cam->get_near() + 0.01f, far_override_));
    }
}

void LayeredCameraRig3D::sync_now(float p_delta) {
    if (!enabled_ || !is_inside_tree()) {
        return;
    }

    const bool stereo = is_xr_stereo_active();
    if (stereo != last_xr_stereo_active_) {
        last_xr_stereo_active_ = stereo;
        emit_signal("xr_stereo_mode_changed", stereo);
    }

    _ensure_managed_cameras(stereo);

    godot::Camera3D *src_cam = _resolve_source_camera();
    const core::ShadowTransformConfigPOD cfg = _build_shadow_config_pod();

    godot::Ref<godot::XRInterface> xr_iface;
    godot::Transform3D xr_origin_xf;
    bool xr_poses_ready = false;
    godot::Vector3 xr_head_center;

    if (stereo) {
        if (godot::XRServer *xrs = godot::XRServer::get_singleton()) {
            xr_iface = xrs->get_primary_interface();
            if (xr_iface.is_valid() && xr_iface->is_initialized() && xr_iface->get_view_count() >= 2) {
                if (godot::Node3D *org = _resolve_node3d(xr_origin_path_)) {
                    xr_origin_xf = org->get_global_transform();
                } else if (src_cam) {
                    if (auto *xr_org = godot::Object::cast_to<godot::XROrigin3D>(src_cam->get_parent())) {
                        xr_origin_xf = xr_org->get_global_transform();
                    }
                }
                const godot::Transform3D e0 = xr_iface->get_transform_for_view(0, xr_origin_xf);
                const godot::Transform3D e1 = xr_iface->get_transform_for_view(1, xr_origin_xf);
                xr_head_center = (e0.origin + e1.origin) * 0.5f;
                xr_poses_ready = true;
            }
        }
    }

    const int32_t eye_count = stereo ? 2 : 1;
    const float delta = std::max(0.0f, p_delta);

    for (int32_t eye = 0; eye < eye_count; ++eye) {
        godot::Camera3D *dst_cam = stereo
            ? (eye == 0 ? get_left_eye_camera() : get_right_eye_camera())
            : get_primary_camera();
        if (!dst_cam) {
            continue;
        }

        godot::Transform3D src_xf;
        if (stereo && xr_poses_ready) {
            src_xf = xr_iface->get_transform_for_view(static_cast<uint32_t>(eye), xr_origin_xf);
        } else if (src_cam) {
            src_xf = (space_mode_ == SPACE_LOCAL) ? src_cam->get_transform() : src_cam->get_global_transform();
        } else {
            src_xf = (space_mode_ == SPACE_LOCAL) ? get_transform() : get_global_transform();
        }

        core::ShadowTransformInputPOD in_pod{};
        write_v3(src_xf.origin, in_pod.position);
        write_q(src_xf.basis.get_rotation_quaternion(), in_pod.rotation_xyzw);
        write_v3(src_xf.basis.get_scale(), in_pod.scale);
        in_pod.eye_index  = static_cast<uint8_t>(eye);
        in_pod.flags      = core::shadow_sync_flags::ENABLED;
        in_pod.owner_slot = static_cast<uint32_t>(eye);
        if (stereo && xr_poses_ready) {
            write_v3(xr_head_center, in_pod.head_center_pos);
            in_pod.has_head_center = 1u;
        } else {
            write_v3(src_xf.origin, in_pod.head_center_pos);
            in_pod.has_head_center = 0u;
        }

        core::ShadowTransformOutputPOD out_pod{};
        core::cinematography::evaluate_shadow_transform_single(
            in_pod,
            cfg,
            delta,
            has_prev_eye_output_[eye] ? &prev_eye_output_[eye] : nullptr,
            out_pod
        );
        prev_eye_output_[eye]     = out_pod;
        has_prev_eye_output_[eye] = true;

        const godot::Quaternion q(
            out_pod.rotation_xyzw[0],
            out_pod.rotation_xyzw[1],
            out_pod.rotation_xyzw[2],
            out_pod.rotation_xyzw[3]
        );
        godot::Basis b(q.normalized());
        b.scale(godot::Vector3(out_pod.scale[0], out_pod.scale[1], out_pod.scale[2]));
        const godot::Transform3D out_xf(b, godot::Vector3(out_pod.position[0], out_pod.position[1], out_pod.position[2]));

        if (space_mode_ == SPACE_LOCAL) {
            dst_cam->set_transform(out_xf);
        } else {
            dst_cam->set_global_transform(out_xf);
        }

        _apply_optical_settings(dst_cam, src_cam);

        if (stereo && sync_xr_asymmetric_frustum_ && xr_poses_ready) {
            const godot::Vector2i vp_size = _compute_target_viewport_size();
            const double aspect = static_cast<double>(vp_size.x) / static_cast<double>(std::max(1, vp_size.y));
            const godot::Projection proj = xr_iface->get_projection_for_view(
                static_cast<uint32_t>(eye),
                aspect,
                dst_cam->get_near(),
                dst_cam->get_far()
            );
            double proj_m[16];
            for (int col = 0; col < 4; ++col) {
                for (int row = 0; row < 4; ++row) {
                    proj_m[col * 4 + row] = static_cast<double>(proj.columns[col][row]);
                }
            }
            core::AsymmetricFrustumParamsPOD frustum{};
            if (core::cinematography::extract_asymmetric_frustum_from_projection(
                    proj_m,
                    dst_cam->get_near(),
                    dst_cam->get_far(),
                    frustum
                )) {
                dst_cam->set_frustum(
                    frustum.frustum_size,
                    godot::Vector2(frustum.offset_x, frustum.offset_y),
                    frustum.near_plane,
                    frustum.far_plane
                );
            }
        }
    }

    emit_signal("layered_cameras_synced", stereo);
}

godot::Camera3D *LayeredCameraRig3D::get_primary_camera() const {
    if (!target_camera_path_.is_empty() && is_inside_tree()) {
        if (auto *cam = godot::Object::cast_to<godot::Camera3D>(get_node_or_null(target_camera_path_))) {
            return cam;
        }
    }
    if (mono_camera_id_.is_valid()) {
        return godot::Object::cast_to<godot::Camera3D>(godot::ObjectDB::get_instance(mono_camera_id_));
    }
    return get_left_eye_camera();
}

godot::Camera3D *LayeredCameraRig3D::get_left_eye_camera() const {
    if (!left_camera_path_.is_empty() && is_inside_tree()) {
        if (auto *cam = godot::Object::cast_to<godot::Camera3D>(get_node_or_null(left_camera_path_))) {
            return cam;
        }
    }
    if (left_camera_id_.is_valid()) {
        return godot::Object::cast_to<godot::Camera3D>(godot::ObjectDB::get_instance(left_camera_id_));
    }
    if (mono_camera_id_.is_valid()) {
        return godot::Object::cast_to<godot::Camera3D>(godot::ObjectDB::get_instance(mono_camera_id_));
    }
    return nullptr;
}

godot::Camera3D *LayeredCameraRig3D::get_right_eye_camera() const {
    if (!right_camera_path_.is_empty() && is_inside_tree()) {
        if (auto *cam = godot::Object::cast_to<godot::Camera3D>(get_node_or_null(right_camera_path_))) {
            return cam;
        }
    }
    if (right_camera_id_.is_valid()) {
        return godot::Object::cast_to<godot::Camera3D>(godot::ObjectDB::get_instance(right_camera_id_));
    }
    return get_left_eye_camera();
}

godot::SubViewport *LayeredCameraRig3D::get_left_eye_viewport() const {
    if (is_xr_stereo_active() && left_viewport_id_.is_valid()) {
        return godot::Object::cast_to<godot::SubViewport>(godot::ObjectDB::get_instance(left_viewport_id_));
    }
    if (mono_viewport_id_.is_valid()) {
        return godot::Object::cast_to<godot::SubViewport>(godot::ObjectDB::get_instance(mono_viewport_id_));
    }
    return nullptr;
}

godot::SubViewport *LayeredCameraRig3D::get_right_eye_viewport() const {
    if (is_xr_stereo_active() && right_viewport_id_.is_valid()) {
        return godot::Object::cast_to<godot::SubViewport>(godot::ObjectDB::get_instance(right_viewport_id_));
    }
    return get_left_eye_viewport();
}

godot::Ref<godot::ViewportTexture> LayeredCameraRig3D::get_left_eye_texture() const {
    if (godot::SubViewport *vp = get_left_eye_viewport()) {
        return vp->get_texture();
    }
    return godot::Ref<godot::ViewportTexture>();
}

godot::Ref<godot::ViewportTexture> LayeredCameraRig3D::get_right_eye_texture() const {
    if (godot::SubViewport *vp = get_right_eye_viewport()) {
        return vp->get_texture();
    }
    return godot::Ref<godot::ViewportTexture>();
}

godot::Plane LayeredCameraRig3D::get_portal_clip_plane_world() const {
    godot::Node3D *anchor = _resolve_node3d(target_anchor_path_);
    if (!anchor) {
        return godot::Plane(godot::Vector3(0.0f, 0.0f, -1.0f), 0.0f);
    }
    const godot::Transform3D xf = anchor->get_global_transform();
    const godot::Vector3 normal = (-xf.basis.get_column(2)).normalized();
    const godot::Vector3 origin = xf.origin + normal * portal_clip_plane_bias_;
    return godot::Plane(normal, origin);
}

godot::Projection LayeredCameraRig3D::get_oblique_projection(int32_t p_eye_index) const {
    godot::Camera3D *cam = (p_eye_index == 1) ? get_right_eye_camera() : get_left_eye_camera();
    if (!cam) {
        return godot::Projection();
    }
    const godot::Projection base_proj = cam->get_camera_projection();
    if (!enable_portal_clip_plane_) {
        return base_proj;
    }

    const godot::Plane world_plane = get_portal_clip_plane_world();
    const godot::Transform3D cam_inv = cam->get_global_transform().affine_inverse();
    const godot::Plane cam_plane = cam_inv.xform(world_plane);

    float in_m[16];
    float out_m[16];
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            in_m[col * 4 + row] = static_cast<float>(base_proj.columns[col][row]);
        }
    }
    const float cp[4] = {
        static_cast<float>(cam_plane.normal.x),
        static_cast<float>(cam_plane.normal.y),
        static_cast<float>(cam_plane.normal.z),
        static_cast<float>(-cam_plane.d)
    };
    core::cinematography::compute_oblique_clip_matrix(in_m, cp, out_m);

    godot::Projection res;
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            res.columns[col][row] = out_m[col * 4 + row];
        }
    }
    return res;
}

void LayeredCameraRig3D::apply_to_portal_material(const godot::Ref<godot::ShaderMaterial> &p_material) const {
    if (!p_material.is_valid()) {
        return;
    }
    p_material->set_shader_parameter("left_eye_texture", get_left_eye_texture());
    p_material->set_shader_parameter("right_eye_texture", get_right_eye_texture());
    p_material->set_shader_parameter("use_stereo_views", is_xr_stereo_active());
    const godot::Plane pl = get_portal_clip_plane_world();
    p_material->set_shader_parameter("portal_clip_plane", godot::Vector4(pl.normal.x, pl.normal.y, pl.normal.z, pl.d));
}

void LayeredCameraRig3D::apply_portal_preset() {
    layer_role_               = ROLE_PORTAL;
    space_mode_               = SPACE_PORTAL_RELATIVE;
    apply_order_              = ORDER_SCALE_THEN_OFFSET;
    position_scalar_          = godot::Vector3(1.0f, 1.0f, 1.0f);
    position_offset_          = godot::Vector3();
    rotation_scalar_          = godot::Vector3(1.0f, 1.0f, 1.0f);
    rotation_offset_          = godot::Vector3();
    xr_ipd_scale_mode_        = IPD_UNITY_WORLD_SCALE;
    enable_portal_clip_plane_ = true;
    transparent_bg_           = false;
    use_render_cull_mask_override_ = false;
    lens_profile_             = CameraLensProfileResource::create_portal_profile();
}

void LayeredCameraRig3D::apply_skybox_3d_preset(float p_skybox_scale, uint32_t p_skybox_layer_mask) {
    const float s             = std::max(0.0001f, p_skybox_scale);
    layer_role_               = ROLE_SKYBOX_3D;
    space_mode_               = SPACE_ANCHOR_RELATIVE;
    apply_order_              = ORDER_SCALE_THEN_OFFSET;
    position_scalar_          = godot::Vector3(s, s, s);
    position_offset_          = godot::Vector3();
    rotation_scalar_          = godot::Vector3(1.0f, 1.0f, 1.0f);
    rotation_offset_          = godot::Vector3();
    xr_ipd_scale_mode_        = IPD_MATCH_POSITION_SCALAR;
    enable_portal_clip_plane_ = false;
    transparent_bg_           = false;
    render_cull_mask_         = p_skybox_layer_mask;
    use_render_cull_mask_override_ = true;
    lens_profile_             = CameraLensProfileResource::create_skybox_3d_profile(p_skybox_layer_mask);
}

void LayeredCameraRig3D::apply_viewmodel_overlay_preset(uint32_t p_viewmodel_layer_mask) {
    layer_role_               = ROLE_VIEWMODEL_OVERLAY;
    space_mode_               = SPACE_GLOBAL;
    apply_order_              = ORDER_SCALE_THEN_OFFSET;
    position_scalar_          = godot::Vector3(1.0f, 1.0f, 1.0f);
    position_offset_          = godot::Vector3();
    rotation_scalar_          = godot::Vector3(1.0f, 1.0f, 1.0f);
    rotation_offset_          = godot::Vector3();
    xr_ipd_scale_mode_        = IPD_UNITY_WORLD_SCALE;
    enable_portal_clip_plane_ = false;
    transparent_bg_           = true;
    render_cull_mask_         = p_viewmodel_layer_mask;
    use_render_cull_mask_override_ = true;
    lens_profile_             = CameraLensProfileResource::create_viewmodel_overlay_profile(p_viewmodel_layer_mask);
}

} // namespace ideam::godot_ext
