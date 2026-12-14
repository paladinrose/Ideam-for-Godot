#include "godot/cinematography/shadow_node_3d.h"

#include "core/cinematography/cinematography_ops.h"
#include "godot/cinematography/data_oriented_cinematography.h"

#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/xr_camera3d.hpp>
#include <godot_cpp/classes/xr_interface.hpp>
#include <godot_cpp/classes/xr_origin3d.hpp>
#include <godot_cpp/classes/xr_server.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/quaternion.hpp>

#include <algorithm>

namespace ideam::godot_ext {

namespace {

inline void write_vec3_pod(const godot::Vector3 &p_v, float r_out[3]) noexcept {
    r_out[0] = static_cast<float>(p_v.x);
    r_out[1] = static_cast<float>(p_v.y);
    r_out[2] = static_cast<float>(p_v.z);
}

inline void write_quat_pod(const godot::Quaternion &p_q, float r_out[4]) noexcept {
    const godot::Quaternion q = p_q.normalized();
    r_out[0] = static_cast<float>(q.x);
    r_out[1] = static_cast<float>(q.y);
    r_out[2] = static_cast<float>(q.z);
    r_out[3] = static_cast<float>(q.w);
}

} // namespace

void ShadowNode3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &ShadowNode3D::set_enabled);
    ClassDB::bind_method(D_METHOD("is_enabled"), &ShadowNode3D::is_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");

    ClassDB::bind_method(D_METHOD("set_space_mode", "mode"), &ShadowNode3D::set_space_mode);
    ClassDB::bind_method(D_METHOD("get_space_mode"), &ShadowNode3D::get_space_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "space_mode", PROPERTY_HINT_ENUM, "Global:0,Local:1,Anchor Relative:2,Portal Relative:3"), "set_space_mode", "get_space_mode");

    ClassDB::bind_method(D_METHOD("set_apply_order", "order"), &ShadowNode3D::set_apply_order);
    ClassDB::bind_method(D_METHOD("get_apply_order"), &ShadowNode3D::get_apply_order);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "apply_order", PROPERTY_HINT_ENUM, "Scale Then Offset:0,Offset Then Scale:1"), "set_apply_order", "get_apply_order");

    ClassDB::bind_method(D_METHOD("set_process_phase", "phase"), &ShadowNode3D::set_process_phase);
    ClassDB::bind_method(D_METHOD("get_process_phase"), &ShadowNode3D::get_process_phase);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "process_phase", PROPERTY_HINT_ENUM, "Idle:0,Physics:1,Manual:2"), "set_process_phase", "get_process_phase");

    ADD_GROUP("Nodes & Anchors", "");
    ClassDB::bind_method(D_METHOD("set_source_node_path", "path"), &ShadowNode3D::set_source_node_path);
    ClassDB::bind_method(D_METHOD("get_source_node_path"), &ShadowNode3D::get_source_node_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "source_node_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"), "set_source_node_path", "get_source_node_path");

    ClassDB::bind_method(D_METHOD("set_target_node_path", "path"), &ShadowNode3D::set_target_node_path);
    ClassDB::bind_method(D_METHOD("get_target_node_path"), &ShadowNode3D::get_target_node_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "target_node_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"), "set_target_node_path", "get_target_node_path");

    ClassDB::bind_method(D_METHOD("set_source_anchor_path", "path"), &ShadowNode3D::set_source_anchor_path);
    ClassDB::bind_method(D_METHOD("get_source_anchor_path"), &ShadowNode3D::get_source_anchor_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "source_anchor_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"), "set_source_anchor_path", "get_source_anchor_path");

    ClassDB::bind_method(D_METHOD("set_target_anchor_path", "path"), &ShadowNode3D::set_target_anchor_path);
    ClassDB::bind_method(D_METHOD("get_target_anchor_path"), &ShadowNode3D::get_target_anchor_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "target_anchor_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"), "set_target_anchor_path", "get_target_anchor_path");

    ADD_GROUP("Transform Shadowing", "");
    ClassDB::bind_method(D_METHOD("set_sync_position", "sync"), &ShadowNode3D::set_sync_position);
    ClassDB::bind_method(D_METHOD("get_sync_position"), &ShadowNode3D::get_sync_position);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "sync_position"), "set_sync_position", "get_sync_position");

    ClassDB::bind_method(D_METHOD("set_sync_rotation", "sync"), &ShadowNode3D::set_sync_rotation);
    ClassDB::bind_method(D_METHOD("get_sync_rotation"), &ShadowNode3D::get_sync_rotation);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "sync_rotation"), "set_sync_rotation", "get_sync_rotation");

    ClassDB::bind_method(D_METHOD("set_sync_scale", "sync"), &ShadowNode3D::set_sync_scale);
    ClassDB::bind_method(D_METHOD("get_sync_scale"), &ShadowNode3D::get_sync_scale);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "sync_scale"), "set_sync_scale", "get_sync_scale");

    ClassDB::bind_method(D_METHOD("set_position_scalar", "scalar"), &ShadowNode3D::set_position_scalar);
    ClassDB::bind_method(D_METHOD("get_position_scalar"), &ShadowNode3D::get_position_scalar);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "position_scalar"), "set_position_scalar", "get_position_scalar");

    ClassDB::bind_method(D_METHOD("set_position_offset", "offset"), &ShadowNode3D::set_position_offset);
    ClassDB::bind_method(D_METHOD("get_position_offset"), &ShadowNode3D::get_position_offset);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "position_offset"), "set_position_offset", "get_position_offset");

    ClassDB::bind_method(D_METHOD("set_rotation_scalar", "scalar"), &ShadowNode3D::set_rotation_scalar);
    ClassDB::bind_method(D_METHOD("get_rotation_scalar"), &ShadowNode3D::get_rotation_scalar);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "rotation_scalar"), "set_rotation_scalar", "get_rotation_scalar");

    ClassDB::bind_method(D_METHOD("set_rotation_offset", "offset_deg"), &ShadowNode3D::set_rotation_offset);
    ClassDB::bind_method(D_METHOD("get_rotation_offset"), &ShadowNode3D::get_rotation_offset);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "rotation_offset"), "set_rotation_offset", "get_rotation_offset");

    ClassDB::bind_method(D_METHOD("set_scale_scalar", "scalar"), &ShadowNode3D::set_scale_scalar);
    ClassDB::bind_method(D_METHOD("get_scale_scalar"), &ShadowNode3D::get_scale_scalar);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "scale_scalar"), "set_scale_scalar", "get_scale_scalar");

    ClassDB::bind_method(D_METHOD("set_scale_offset", "offset"), &ShadowNode3D::set_scale_offset);
    ClassDB::bind_method(D_METHOD("get_scale_offset"), &ShadowNode3D::get_scale_offset);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "scale_offset"), "set_scale_offset", "get_scale_offset");

    ClassDB::bind_method(D_METHOD("set_damping_speed", "speed"), &ShadowNode3D::set_damping_speed);
    ClassDB::bind_method(D_METHOD("get_damping_speed"), &ShadowNode3D::get_damping_speed);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "damping_speed", PROPERTY_HINT_RANGE, "0.0,60.0,0.1,or_greater"), "set_damping_speed", "get_damping_speed");

    ADD_GROUP("XR Pose Tracking", "xr_");
    ClassDB::bind_method(D_METHOD("set_xr_eye_mode", "mode"), &ShadowNode3D::set_xr_eye_mode);
    ClassDB::bind_method(D_METHOD("get_xr_eye_mode"), &ShadowNode3D::get_xr_eye_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "xr_eye_mode", PROPERTY_HINT_ENUM, "Node Pose:0,Center Head:1,Left Eye:2,Right Eye:3"), "set_xr_eye_mode", "get_xr_eye_mode");

    ClassDB::bind_method(D_METHOD("set_xr_origin_path", "path"), &ShadowNode3D::set_xr_origin_path);
    ClassDB::bind_method(D_METHOD("get_xr_origin_path"), &ShadowNode3D::get_xr_origin_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "xr_origin_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "XROrigin3D"), "set_xr_origin_path", "get_xr_origin_path");

    ClassDB::bind_method(D_METHOD("set_xr_ipd_scale_mode", "mode"), &ShadowNode3D::set_xr_ipd_scale_mode);
    ClassDB::bind_method(D_METHOD("get_xr_ipd_scale_mode"), &ShadowNode3D::get_xr_ipd_scale_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "xr_ipd_scale_mode", PROPERTY_HINT_ENUM, "Match Position Scalar:0,Unity World Scale:1,Custom Scale:2"), "set_xr_ipd_scale_mode", "get_xr_ipd_scale_mode");

    ClassDB::bind_method(D_METHOD("set_xr_custom_ipd_scale", "scale"), &ShadowNode3D::set_xr_custom_ipd_scale);
    ClassDB::bind_method(D_METHOD("get_xr_custom_ipd_scale"), &ShadowNode3D::get_xr_custom_ipd_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "xr_custom_ipd_scale", PROPERTY_HINT_RANGE, "0.0,10.0,0.01,or_greater"), "set_xr_custom_ipd_scale", "get_xr_custom_ipd_scale");

    ClassDB::bind_method(D_METHOD("sync_now", "delta"), &ShadowNode3D::sync_now, DEFVAL(0.0f));
    ClassDB::bind_method(D_METHOD("reset_damping"), &ShadowNode3D::reset_damping);
    ClassDB::bind_method(D_METHOD("get_last_synced_transform"), &ShadowNode3D::get_last_synced_transform);
    ClassDB::bind_method(D_METHOD("configure_skybox_3d", "scale"), &ShadowNode3D::configure_skybox_3d, DEFVAL(0.0625f));
    ClassDB::bind_method(D_METHOD("configure_portal_pair", "entry_anchor", "exit_anchor"), &ShadowNode3D::configure_portal_pair);

    ADD_SIGNAL(MethodInfo("transform_synced", PropertyInfo(Variant::TRANSFORM3D, "transform")));

    BIND_ENUM_CONSTANT(SPACE_GLOBAL);
    BIND_ENUM_CONSTANT(SPACE_LOCAL);
    BIND_ENUM_CONSTANT(SPACE_ANCHOR_RELATIVE);
    BIND_ENUM_CONSTANT(SPACE_PORTAL_RELATIVE);

    BIND_ENUM_CONSTANT(ORDER_SCALE_THEN_OFFSET);
    BIND_ENUM_CONSTANT(ORDER_OFFSET_THEN_SCALE);

    BIND_ENUM_CONSTANT(PHASE_IDLE);
    BIND_ENUM_CONSTANT(PHASE_PHYSICS);
    BIND_ENUM_CONSTANT(PHASE_MANUAL);

    BIND_ENUM_CONSTANT(XR_TRACK_NODE_POSE);
    BIND_ENUM_CONSTANT(XR_TRACK_CENTER_HEAD);
    BIND_ENUM_CONSTANT(XR_TRACK_LEFT_EYE);
    BIND_ENUM_CONSTANT(XR_TRACK_RIGHT_EYE);

    BIND_ENUM_CONSTANT(IPD_MATCH_POSITION_SCALAR);
    BIND_ENUM_CONSTANT(IPD_UNITY_WORLD_SCALE);
    BIND_ENUM_CONSTANT(IPD_CUSTOM_SCALE);
}

void ShadowNode3D::_enter_tree() {
    if (DataOrientedCinematography *coord = DataOrientedCinematography::get_active_coordinator()) {
        coord->register_shadow_node(this);
    }
    _update_process_flags();
}

void ShadowNode3D::_exit_tree() {
    if (DataOrientedCinematography *coord = DataOrientedCinematography::get_active_coordinator()) {
        coord->unregister_shadow_node(this);
    }
    coordinator_managed_ = false;
}

void ShadowNode3D::_ready() {
    _update_process_flags();
}

void ShadowNode3D::_process(double p_delta) {
    if (!enabled_ || coordinator_managed_ || process_phase_ != PHASE_IDLE) {
        return;
    }
    (void)sync_now(static_cast<float>(p_delta));
}

void ShadowNode3D::_physics_process(double p_delta) {
    if (!enabled_ || coordinator_managed_ || process_phase_ != PHASE_PHYSICS) {
        return;
    }
    (void)sync_now(static_cast<float>(p_delta));
}

void ShadowNode3D::_update_process_flags() {
    if (!is_inside_tree()) {
        return;
    }
    const bool active = enabled_ && !coordinator_managed_;
    set_process(active && process_phase_ == PHASE_IDLE);
    set_physics_process(active && process_phase_ == PHASE_PHYSICS);
}

godot::Node3D *ShadowNode3D::_resolve_node3d(const godot::NodePath &p_path) const {
    if (p_path.is_empty() || !is_inside_tree()) {
        return nullptr;
    }
    return godot::Object::cast_to<godot::Node3D>(get_node_or_null(p_path));
}

void ShadowNode3D::set_enabled(bool p_enabled) {
    enabled_ = p_enabled;
    _update_process_flags();
}

void ShadowNode3D::set_space_mode(int32_t p_mode) {
    space_mode_ = std::clamp<int32_t>(p_mode, 0, 3);
}

void ShadowNode3D::set_apply_order(int32_t p_order) {
    apply_order_ = std::clamp<int32_t>(p_order, 0, 1);
}

void ShadowNode3D::set_process_phase(int32_t p_phase) {
    process_phase_ = std::clamp<int32_t>(p_phase, 0, 2);
    _update_process_flags();
}

void ShadowNode3D::set_source_node_path(const godot::NodePath &p_path) { source_node_path_ = p_path; }
void ShadowNode3D::set_target_node_path(const godot::NodePath &p_path) { target_node_path_ = p_path; }
void ShadowNode3D::set_source_anchor_path(const godot::NodePath &p_path) { source_anchor_path_ = p_path; }
void ShadowNode3D::set_target_anchor_path(const godot::NodePath &p_path) { target_anchor_path_ = p_path; }
void ShadowNode3D::set_xr_origin_path(const godot::NodePath &p_path) { xr_origin_path_ = p_path; }

void ShadowNode3D::set_sync_position(bool p_sync) { sync_position_ = p_sync; }
void ShadowNode3D::set_sync_rotation(bool p_sync) { sync_rotation_ = p_sync; }
void ShadowNode3D::set_sync_scale(bool p_sync) { sync_scale_ = p_sync; }

void ShadowNode3D::set_position_scalar(const godot::Vector3 &p_scalar) { position_scalar_ = p_scalar; }
void ShadowNode3D::set_position_offset(const godot::Vector3 &p_offset) { position_offset_ = p_offset; }
void ShadowNode3D::set_rotation_scalar(const godot::Vector3 &p_scalar) { rotation_scalar_ = p_scalar; }
void ShadowNode3D::set_rotation_offset(const godot::Vector3 &p_offset_deg) { rotation_offset_ = p_offset_deg; }
void ShadowNode3D::set_scale_scalar(const godot::Vector3 &p_scalar) { scale_scalar_ = p_scalar; }
void ShadowNode3D::set_scale_offset(const godot::Vector3 &p_offset) { scale_offset_ = p_offset; }
void ShadowNode3D::set_damping_speed(float p_speed) { damping_speed_ = std::max(0.0f, p_speed); }

void ShadowNode3D::set_xr_eye_mode(int32_t p_mode) { xr_eye_mode_ = std::clamp<int32_t>(p_mode, 0, 3); }
void ShadowNode3D::set_xr_ipd_scale_mode(int32_t p_mode) { xr_ipd_scale_mode_ = std::clamp<int32_t>(p_mode, 0, 2); }
void ShadowNode3D::set_xr_custom_ipd_scale(float p_scale) { xr_custom_ipd_scale_ = std::max(0.0f, p_scale); }

void ShadowNode3D::set_coordinator_managed(bool p_managed) {
    coordinator_managed_ = p_managed;
    _update_process_flags();
}

void ShadowNode3D::configure_skybox_3d(float p_scale) {
    const float s = std::max(0.0001f, p_scale);
    space_mode_        = SPACE_ANCHOR_RELATIVE;
    apply_order_       = ORDER_SCALE_THEN_OFFSET;
    position_scalar_   = godot::Vector3(s, s, s);
    position_offset_   = godot::Vector3();
    rotation_scalar_   = godot::Vector3(1.0f, 1.0f, 1.0f);
    rotation_offset_   = godot::Vector3();
    scale_scalar_      = godot::Vector3(1.0f, 1.0f, 1.0f);
    scale_offset_      = godot::Vector3();
    xr_ipd_scale_mode_ = IPD_MATCH_POSITION_SCALAR;
}

void ShadowNode3D::configure_portal_pair(const godot::NodePath &p_entry_anchor, const godot::NodePath &p_exit_anchor) {
    space_mode_        = SPACE_PORTAL_RELATIVE;
    apply_order_       = ORDER_SCALE_THEN_OFFSET;
    source_anchor_path_ = p_entry_anchor;
    target_anchor_path_ = p_exit_anchor;
    position_scalar_   = godot::Vector3(1.0f, 1.0f, 1.0f);
    position_offset_   = godot::Vector3();
    rotation_scalar_   = godot::Vector3(1.0f, 1.0f, 1.0f);
    rotation_offset_   = godot::Vector3();
    xr_ipd_scale_mode_ = IPD_UNITY_WORLD_SCALE;
}

core::ShadowTransformConfigPOD ShadowNode3D::build_config_pod() const {
    core::ShadowTransformConfigPOD cfg{};
    write_vec3_pod(position_scalar_, cfg.position_scalar);
    write_vec3_pod(position_offset_, cfg.position_offset);
    write_vec3_pod(rotation_scalar_, cfg.rotation_scalar);
    write_vec3_pod(rotation_offset_ * core::kCinematographyDeg2Rad, cfg.rotation_offset_rad);
    write_vec3_pod(scale_scalar_, cfg.scale_scalar);
    write_vec3_pod(scale_offset_, cfg.scale_offset);

    cfg.damping_speed    = damping_speed_;
    cfg.custom_ipd_scale = xr_custom_ipd_scale_;
    cfg.space_mode       = static_cast<uint8_t>(space_mode_);
    cfg.apply_order      = static_cast<uint8_t>(apply_order_);
    cfg.ipd_scale_mode   = static_cast<uint8_t>(xr_ipd_scale_mode_);
    cfg.eye_mode         = static_cast<uint8_t>(xr_eye_mode_);

    uint32_t flags = 0u;
    if (enabled_) flags |= core::shadow_sync_flags::ENABLED;
    if (sync_position_) flags |= core::shadow_sync_flags::POSITION;
    if (sync_rotation_) flags |= core::shadow_sync_flags::ROTATION;
    if (sync_scale_) flags |= core::shadow_sync_flags::SCALE;
    if (space_mode_ == SPACE_PORTAL_RELATIVE) flags |= core::shadow_sync_flags::PORTAL_FLIP_180;
    cfg.sync_flags = flags;

    if (godot::Node3D *src_anchor = _resolve_node3d(source_anchor_path_)) {
        const godot::Transform3D xf = src_anchor->get_global_transform();
        write_vec3_pod(xf.origin, cfg.source_anchor_pos);
        write_quat_pod(xf.basis.get_rotation_quaternion(), cfg.source_anchor_quat);
        write_vec3_pod(xf.basis.get_scale(), cfg.source_anchor_scale);
    }
    if (godot::Node3D *dst_anchor = _resolve_node3d(target_anchor_path_)) {
        const godot::Transform3D xf = dst_anchor->get_global_transform();
        write_vec3_pod(xf.origin, cfg.target_anchor_pos);
        write_quat_pod(xf.basis.get_rotation_quaternion(), cfg.target_anchor_quat);
        write_vec3_pod(xf.basis.get_scale(), cfg.target_anchor_scale);
    }

    return cfg;
}

bool ShadowNode3D::stage_for_dod(
    uint32_t p_slot,
    core::ShadowTransformInputPOD &r_input,
    core::ShadowTransformConfigPOD &r_config
) const {
    if (!enabled_ || !is_inside_tree()) {
        return false;
    }

    godot::Node3D *src = _resolve_node3d(source_node_path_);
    if (!src && xr_eye_mode_ == XR_TRACK_NODE_POSE) {
        if (godot::Viewport *vp = get_viewport()) {
            src = vp->get_camera_3d();
        }
    }

    godot::Transform3D sampled_xf;
    bool have_sampled = false;
    bool have_head_center = false;
    godot::Vector3 head_center;

    if (xr_eye_mode_ != XR_TRACK_NODE_POSE) {
        if (godot::XRServer *xrs = godot::XRServer::get_singleton()) {
            const godot::Ref<godot::XRInterface> xr_iface = xrs->get_primary_interface();
            if (xr_iface.is_valid() && xr_iface->is_initialized() && xr_iface->get_view_count() >= 1) {
                godot::Transform3D origin_xf;
                if (godot::Node3D *org = _resolve_node3d(xr_origin_path_)) {
                    origin_xf = org->get_global_transform();
                } else if (src) {
                    if (auto *xr_org = godot::Object::cast_to<godot::XROrigin3D>(src->get_parent())) {
                        origin_xf = xr_org->get_global_transform();
                    }
                }
                const uint32_t views = xr_iface->get_view_count();
                if (xr_eye_mode_ == XR_TRACK_LEFT_EYE) {
                    sampled_xf = xr_iface->get_transform_for_view(0, origin_xf);
                    have_sampled = true;
                    r_input.eye_index = 0u;
                } else if (xr_eye_mode_ == XR_TRACK_RIGHT_EYE && views >= 2) {
                    sampled_xf = xr_iface->get_transform_for_view(1, origin_xf);
                    have_sampled = true;
                    r_input.eye_index = 1u;
                } else {
                    const godot::Transform3D eye0 = xr_iface->get_transform_for_view(0, origin_xf);
                    if (views >= 2) {
                        const godot::Transform3D eye1 = xr_iface->get_transform_for_view(1, origin_xf);
                        sampled_xf = eye0;
                        sampled_xf.origin = (eye0.origin + eye1.origin) * 0.5f;
                    } else {
                        sampled_xf = eye0;
                    }
                    have_sampled = true;
                }
                if (views >= 2) {
                    const godot::Transform3D eye0 = xr_iface->get_transform_for_view(0, origin_xf);
                    const godot::Transform3D eye1 = xr_iface->get_transform_for_view(1, origin_xf);
                    head_center = (eye0.origin + eye1.origin) * 0.5f;
                    have_head_center = true;
                }
            }
        }
    }

    if (!have_sampled) {
        if (!src) {
            return false;
        }
        sampled_xf = (space_mode_ == SPACE_LOCAL) ? src->get_transform() : src->get_global_transform();
        r_input.eye_index = 0u;
    }

    write_vec3_pod(sampled_xf.origin, r_input.position);
    write_quat_pod(sampled_xf.basis.get_rotation_quaternion(), r_input.rotation_xyzw);
    write_vec3_pod(sampled_xf.basis.get_scale(), r_input.scale);
    if (have_head_center) {
        write_vec3_pod(head_center, r_input.head_center_pos);
        r_input.has_head_center = 1u;
    } else {
        write_vec3_pod(sampled_xf.origin, r_input.head_center_pos);
        r_input.has_head_center = 0u;
    }
    r_input.flags      = core::shadow_sync_flags::ENABLED;
    r_input.owner_slot = p_slot;

    r_config = build_config_pod();
    return true;
}

void ShadowNode3D::apply_dod_output(const core::ShadowTransformOutputPOD &p_output, bool p_emit_signal) {
    prev_output_     = p_output;
    has_prev_output_ = true;

    const godot::Quaternion q(
        p_output.rotation_xyzw[0],
        p_output.rotation_xyzw[1],
        p_output.rotation_xyzw[2],
        p_output.rotation_xyzw[3]
    );
    godot::Basis b(q.normalized());
    b.scale(godot::Vector3(p_output.scale[0], p_output.scale[1], p_output.scale[2]));
    const godot::Transform3D out_xf(b, godot::Vector3(p_output.position[0], p_output.position[1], p_output.position[2]));
    last_synced_transform_ = out_xf;

    godot::Node3D *dst = _resolve_node3d(target_node_path_);
    if (!dst) {
        dst = this;
    }
    if (space_mode_ == SPACE_LOCAL) {
        dst->set_transform(out_xf);
    } else {
        dst->set_global_transform(out_xf);
    }

    if (p_emit_signal) {
        emit_signal("transform_synced", out_xf);
    }
}

godot::Transform3D ShadowNode3D::sync_now(float p_delta) {
    core::ShadowTransformInputPOD in_pod{};
    core::ShadowTransformConfigPOD cfg_pod{};
    if (!stage_for_dod(0u, in_pod, cfg_pod)) {
        return last_synced_transform_;
    }

    core::ShadowTransformOutputPOD out_pod{};
    core::cinematography::evaluate_shadow_transform_single(
        in_pod,
        cfg_pod,
        std::max(0.0f, p_delta),
        has_prev_output_ ? &prev_output_ : nullptr,
        out_pod
    );
    apply_dod_output(out_pod, true);
    return last_synced_transform_;
}

} // namespace ideam::godot_ext
