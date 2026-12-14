#include "godot/cinematography/camera_rig_3d.h"

#include "godot/cinematography/data_oriented_cinematography.h"

#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

void CameraRig3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_active", "active"), &CameraRig3D::set_active);
    ClassDB::bind_method(D_METHOD("is_active"), &CameraRig3D::is_active);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "active"), "set_active", "is_active");

    ClassDB::bind_method(D_METHOD("set_priority", "priority"), &CameraRig3D::set_priority);
    ClassDB::bind_method(D_METHOD("get_priority"), &CameraRig3D::get_priority);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "priority"), "set_priority", "get_priority");

    ClassDB::bind_method(D_METHOD("set_blend_weight", "weight"), &CameraRig3D::set_blend_weight);
    ClassDB::bind_method(D_METHOD("get_blend_weight"), &CameraRig3D::get_blend_weight);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "blend_weight", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_blend_weight", "get_blend_weight");

    ClassDB::bind_method(D_METHOD("set_rig_mode", "mode"), &CameraRig3D::set_rig_mode);
    ClassDB::bind_method(D_METHOD("get_rig_mode"), &CameraRig3D::get_rig_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "rig_mode", PROPERTY_HINT_ENUM, "Static:0,Follow Look-At:1,Spline Rail:2,Orbit:3,XR Comfort Anchor:4"), "set_rig_mode", "get_rig_mode");

    ClassDB::bind_method(D_METHOD("set_xr_comfort_mode", "mode"), &CameraRig3D::set_xr_comfort_mode);
    ClassDB::bind_method(D_METHOD("get_xr_comfort_mode"), &CameraRig3D::get_xr_comfort_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "xr_comfort_mode", PROPERTY_HINT_ENUM, "Full 6DoF:0,Horizon Locked (No Roll):1,Translation Only (No Pitch/Roll):2,Snap Cut Only:3"), "set_xr_comfort_mode", "get_xr_comfort_mode");

    ADD_GROUP("Lens", "");
    ClassDB::bind_method(D_METHOD("set_lens_profile", "profile"), &CameraRig3D::set_lens_profile);
    ClassDB::bind_method(D_METHOD("get_lens_profile"), &CameraRig3D::get_lens_profile);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "lens_profile", PROPERTY_HINT_RESOURCE_TYPE, "CameraLensProfileResource"), "set_lens_profile", "get_lens_profile");

    ClassDB::bind_method(D_METHOD("set_fov", "fov"), &CameraRig3D::set_fov);
    ClassDB::bind_method(D_METHOD("get_fov"), &CameraRig3D::get_fov);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fov", PROPERTY_HINT_RANGE, "1.0,179.0,0.1"), "set_fov", "get_fov");

    ClassDB::bind_method(D_METHOD("set_near_plane", "near_plane"), &CameraRig3D::set_near_plane);
    ClassDB::bind_method(D_METHOD("get_near_plane"), &CameraRig3D::get_near_plane);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "near_plane", PROPERTY_HINT_RANGE, "0.001,100.0,0.001,or_greater"), "set_near_plane", "get_near_plane");

    ClassDB::bind_method(D_METHOD("set_far_plane", "far_plane"), &CameraRig3D::set_far_plane);
    ClassDB::bind_method(D_METHOD("get_far_plane"), &CameraRig3D::get_far_plane);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "far_plane", PROPERTY_HINT_RANGE, "0.1,100000.0,0.1,or_greater"), "set_far_plane", "get_far_plane");

    ADD_GROUP("Follow & Look-At", "");
    ClassDB::bind_method(D_METHOD("set_follow_target_path", "path"), &CameraRig3D::set_follow_target_path);
    ClassDB::bind_method(D_METHOD("get_follow_target_path"), &CameraRig3D::get_follow_target_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "follow_target_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"), "set_follow_target_path", "get_follow_target_path");

    ClassDB::bind_method(D_METHOD("set_look_at_target_path", "path"), &CameraRig3D::set_look_at_target_path);
    ClassDB::bind_method(D_METHOD("get_look_at_target_path"), &CameraRig3D::get_look_at_target_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "look_at_target_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"), "set_look_at_target_path", "get_look_at_target_path");

    ClassDB::bind_method(D_METHOD("set_follow_offset", "offset"), &CameraRig3D::set_follow_offset);
    ClassDB::bind_method(D_METHOD("get_follow_offset"), &CameraRig3D::get_follow_offset);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "follow_offset"), "set_follow_offset", "get_follow_offset");

    ClassDB::bind_method(D_METHOD("set_position_damping", "damping"), &CameraRig3D::set_position_damping);
    ClassDB::bind_method(D_METHOD("get_position_damping"), &CameraRig3D::get_position_damping);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "position_damping", PROPERTY_HINT_RANGE, "0.0,60.0,0.1,or_greater"), "set_position_damping", "get_position_damping");

    ClassDB::bind_method(D_METHOD("set_rotation_damping", "damping"), &CameraRig3D::set_rotation_damping);
    ClassDB::bind_method(D_METHOD("get_rotation_damping"), &CameraRig3D::get_rotation_damping);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "rotation_damping", PROPERTY_HINT_RANGE, "0.0,60.0,0.1,or_greater"), "set_rotation_damping", "get_rotation_damping");

    ADD_GROUP("Spline Rail", "rail_");
    ClassDB::bind_method(D_METHOD("set_rail_spline", "spline"), &CameraRig3D::set_rail_spline);
    ClassDB::bind_method(D_METHOD("get_rail_spline"), &CameraRig3D::get_rail_spline);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "rail_spline", PROPERTY_HINT_RESOURCE_TYPE, "Spline3DResource"), "set_rail_spline", "get_rail_spline");

    ClassDB::bind_method(D_METHOD("set_rail_spline_node_path", "path"), &CameraRig3D::set_rail_spline_node_path);
    ClassDB::bind_method(D_METHOD("get_rail_spline_node_path"), &CameraRig3D::get_rail_spline_node_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "rail_spline_node_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "SplineNode3D"), "set_rail_spline_node_path", "get_rail_spline_node_path");

    ClassDB::bind_method(D_METHOD("set_rail_percent", "percent"), &CameraRig3D::set_rail_percent);
    ClassDB::bind_method(D_METHOD("get_rail_percent"), &CameraRig3D::get_rail_percent);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "rail_percent", PROPERTY_HINT_RANGE, "0.0,1.0,0.001"), "set_rail_percent", "get_rail_percent");

    ClassDB::bind_method(D_METHOD("set_rail_speed", "speed"), &CameraRig3D::set_rail_speed);
    ClassDB::bind_method(D_METHOD("get_rail_speed"), &CameraRig3D::get_rail_speed);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "rail_speed"), "set_rail_speed", "get_rail_speed");

    ClassDB::bind_method(D_METHOD("set_rail_loop", "loop"), &CameraRig3D::set_rail_loop);
    ClassDB::bind_method(D_METHOD("get_rail_loop"), &CameraRig3D::get_rail_loop);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "rail_loop"), "set_rail_loop", "get_rail_loop");

    ClassDB::bind_method(D_METHOD("set_rail_use_bishop_frames", "use_bishop"), &CameraRig3D::set_rail_use_bishop_frames);
    ClassDB::bind_method(D_METHOD("get_rail_use_bishop_frames"), &CameraRig3D::get_rail_use_bishop_frames);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "rail_use_bishop_frames"), "set_rail_use_bishop_frames", "get_rail_use_bishop_frames");

    ClassDB::bind_method(D_METHOD("set_rail_auto_project_follow_target", "auto_project"), &CameraRig3D::set_rail_auto_project_follow_target);
    ClassDB::bind_method(D_METHOD("get_rail_auto_project_follow_target"), &CameraRig3D::get_rail_auto_project_follow_target);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "rail_auto_project_follow_target"), "set_rail_auto_project_follow_target", "get_rail_auto_project_follow_target");

    ADD_GROUP("Orbit", "orbit_");
    ClassDB::bind_method(D_METHOD("set_orbit_radius", "radius"), &CameraRig3D::set_orbit_radius);
    ClassDB::bind_method(D_METHOD("get_orbit_radius"), &CameraRig3D::get_orbit_radius);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "orbit_radius", PROPERTY_HINT_RANGE, "0.1,500.0,0.1,or_greater"), "set_orbit_radius", "get_orbit_radius");

    ClassDB::bind_method(D_METHOD("set_orbit_pitch_deg", "pitch"), &CameraRig3D::set_orbit_pitch_deg);
    ClassDB::bind_method(D_METHOD("get_orbit_pitch_deg"), &CameraRig3D::get_orbit_pitch_deg);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "orbit_pitch_deg", PROPERTY_HINT_RANGE, "-89.0,89.0,0.5"), "set_orbit_pitch_deg", "get_orbit_pitch_deg");

    ClassDB::bind_method(D_METHOD("set_orbit_yaw_deg", "yaw"), &CameraRig3D::set_orbit_yaw_deg);
    ClassDB::bind_method(D_METHOD("get_orbit_yaw_deg"), &CameraRig3D::get_orbit_yaw_deg);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "orbit_yaw_deg", PROPERTY_HINT_RANGE, "-180.0,180.0,0.5,or_less,or_greater"), "set_orbit_yaw_deg", "get_orbit_yaw_deg");

    ClassDB::bind_method(D_METHOD("set_orbit_angular_speed_deg", "speed"), &CameraRig3D::set_orbit_angular_speed_deg);
    ClassDB::bind_method(D_METHOD("get_orbit_angular_speed_deg"), &CameraRig3D::get_orbit_angular_speed_deg);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "orbit_angular_speed_deg"), "set_orbit_angular_speed_deg", "get_orbit_angular_speed_deg");

    ADD_GROUP("Trauma Shake", "shake_");
    ClassDB::bind_method(D_METHOD("set_shake_trauma", "trauma"), &CameraRig3D::set_shake_trauma);
    ClassDB::bind_method(D_METHOD("get_shake_trauma"), &CameraRig3D::get_shake_trauma);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "shake_trauma", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_shake_trauma", "get_shake_trauma");

    ClassDB::bind_method(D_METHOD("set_shake_decay", "decay"), &CameraRig3D::set_shake_decay);
    ClassDB::bind_method(D_METHOD("get_shake_decay"), &CameraRig3D::get_shake_decay);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "shake_decay", PROPERTY_HINT_RANGE, "0.0,20.0,0.1,or_greater"), "set_shake_decay", "get_shake_decay");

    ClassDB::bind_method(D_METHOD("set_shake_seed", "seed"), &CameraRig3D::set_shake_seed);
    ClassDB::bind_method(D_METHOD("get_shake_seed"), &CameraRig3D::get_shake_seed);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "shake_seed"), "set_shake_seed", "get_shake_seed");

    ClassDB::bind_method(D_METHOD("add_trauma", "amount"), &CameraRig3D::add_trauma);
    ClassDB::bind_method(D_METHOD("evaluate_rig", "delta"), &CameraRig3D::evaluate_rig);
    ClassDB::bind_method(D_METHOD("get_evaluated_transform"), &CameraRig3D::get_evaluated_transform);

    BIND_ENUM_CONSTANT(RIG_STATIC);
    BIND_ENUM_CONSTANT(RIG_FOLLOW_LOOK_AT);
    BIND_ENUM_CONSTANT(RIG_SPLINE_RAIL);
    BIND_ENUM_CONSTANT(RIG_ORBIT);
    BIND_ENUM_CONSTANT(RIG_XR_COMFORT_ANCHOR);

    BIND_ENUM_CONSTANT(COMFORT_FULL_6DOF);
    BIND_ENUM_CONSTANT(COMFORT_HORIZON_LOCKED_NO_ROLL);
    BIND_ENUM_CONSTANT(COMFORT_TRANSLATION_ONLY_NO_PITCH_ROLL);
    BIND_ENUM_CONSTANT(COMFORT_SNAP_CUT_ONLY);
}

void CameraRig3D::_enter_tree() {
    if (DataOrientedCinematography *coord = DataOrientedCinematography::get_active_coordinator()) {
        coord->register_camera_rig(this);
    }
}

void CameraRig3D::_exit_tree() {
    if (DataOrientedCinematography *coord = DataOrientedCinematography::get_active_coordinator()) {
        coord->unregister_camera_rig(this);
    }
    has_evaluated_once_ = false;
}

godot::Node3D *CameraRig3D::_resolve_node3d(const godot::NodePath &p_path) const {
    if (p_path.is_empty() || !is_inside_tree()) {
        return nullptr;
    }
    return godot::Object::cast_to<godot::Node3D>(get_node_or_null(p_path));
}

void CameraRig3D::set_active(bool p_active) { active_ = p_active; }
void CameraRig3D::set_priority(int32_t p_priority) { priority_ = p_priority; }
void CameraRig3D::set_blend_weight(float p_weight) { blend_weight_ = std::clamp(p_weight, 0.0f, 1.0f); }
void CameraRig3D::set_rig_mode(int32_t p_mode) { rig_mode_ = std::clamp<int32_t>(p_mode, 0, 4); }
void CameraRig3D::set_xr_comfort_mode(int32_t p_mode) { xr_comfort_mode_ = std::clamp<int32_t>(p_mode, 0, 3); }
void CameraRig3D::set_lens_profile(const godot::Ref<CameraLensProfileResource> &p_profile) { lens_profile_ = p_profile; }
void CameraRig3D::set_fov(float p_fov) { fov_ = std::clamp(p_fov, 1.0f, 179.0f); }
void CameraRig3D::set_near_plane(float p_near) {
    near_plane_ = std::max(0.001f, p_near);
    if (far_plane_ <= near_plane_) far_plane_ = near_plane_ + 0.1f;
}
void CameraRig3D::set_far_plane(float p_far) { far_plane_ = std::max(near_plane_ + 0.01f, p_far); }
void CameraRig3D::set_follow_target_path(const godot::NodePath &p_path) { follow_target_path_ = p_path; }
void CameraRig3D::set_look_at_target_path(const godot::NodePath &p_path) { look_at_target_path_ = p_path; }
void CameraRig3D::set_follow_offset(const godot::Vector3 &p_offset) { follow_offset_ = p_offset; }
void CameraRig3D::set_position_damping(float p_damping) { position_damping_ = std::max(0.0f, p_damping); }
void CameraRig3D::set_rotation_damping(float p_damping) { rotation_damping_ = std::max(0.0f, p_damping); }
void CameraRig3D::set_rail_spline(const godot::Ref<Spline3DResource> &p_spline) { rail_spline_ = p_spline; }
void CameraRig3D::set_rail_spline_node_path(const godot::NodePath &p_path) { rail_spline_node_path_ = p_path; }
void CameraRig3D::set_rail_percent(float p_percent) { rail_percent_ = std::clamp(p_percent, 0.0f, 1.0f); }
void CameraRig3D::set_rail_speed(float p_speed) { rail_speed_ = p_speed; }
void CameraRig3D::set_rail_loop(bool p_loop) { rail_loop_ = p_loop; }
void CameraRig3D::set_rail_use_bishop_frames(bool p_use) { rail_use_bishop_frames_ = p_use; }
void CameraRig3D::set_rail_auto_project_follow_target(bool p_auto) { rail_auto_project_follow_target_ = p_auto; }
void CameraRig3D::set_orbit_radius(float p_radius) { orbit_radius_ = std::max(0.1f, p_radius); }
void CameraRig3D::set_orbit_pitch_deg(float p_pitch) { orbit_pitch_deg_ = std::clamp(p_pitch, -89.0f, 89.0f); }
void CameraRig3D::set_orbit_yaw_deg(float p_yaw) { orbit_yaw_deg_ = p_yaw; }
void CameraRig3D::set_orbit_angular_speed_deg(float p_speed) { orbit_angular_speed_deg_ = p_speed; }
void CameraRig3D::set_shake_trauma(float p_trauma) { shake_trauma_ = std::clamp(p_trauma, 0.0f, 1.0f); }
void CameraRig3D::set_shake_decay(float p_decay) { shake_decay_ = std::max(0.0f, p_decay); }
void CameraRig3D::set_shake_seed(uint32_t p_seed) { shake_seed_ = p_seed; }

void CameraRig3D::add_trauma(float p_amount) {
    shake_trauma_ = std::clamp(shake_trauma_ + std::max(0.0f, p_amount), 0.0f, 1.0f);
}

godot::Transform3D CameraRig3D::evaluate_rig(float p_delta) {
    const float dt = std::max(0.0f, p_delta);
    if (shake_trauma_ > 0.0f && dt > 0.0f) {
        shake_trauma_ = std::max(0.0f, shake_trauma_ - shake_decay_ * dt);
    }

    godot::Transform3D target_xf = is_inside_tree() ? get_global_transform() : godot::Transform3D();
    godot::Node3D *follow = _resolve_node3d(follow_target_path_);
    godot::Node3D *look_at = _resolve_node3d(look_at_target_path_);

    if (rig_mode_ == RIG_FOLLOW_LOOK_AT || rig_mode_ == RIG_XR_COMFORT_ANCHOR) {
        if (follow) {
            const godot::Transform3D fxf = follow->get_global_transform();
            if (rig_mode_ == RIG_XR_COMFORT_ANCHOR) {
                target_xf.origin = fxf.origin + follow_offset_;
                const godot::Vector3 euler = fxf.basis.get_euler();
                target_xf.basis = godot::Basis::from_euler(godot::Vector3(0.0f, euler.y, 0.0f));
            } else {
                target_xf.origin = fxf.xform(follow_offset_);
                target_xf.basis  = fxf.basis.orthonormalized();
            }
        }
    } else if (rig_mode_ == RIG_ORBIT) {
        orbit_yaw_deg_ += orbit_angular_speed_deg_ * dt;
        const float pitch_r = orbit_pitch_deg_ * core::kCinematographyDeg2Rad;
        const float yaw_r   = orbit_yaw_deg_ * core::kCinematographyDeg2Rad;
        const float cp = std::cos(pitch_r);
        const godot::Vector3 dir(
            std::sin(yaw_r) * cp,
            -std::sin(pitch_r),
            std::cos(yaw_r) * cp
        );
        const godot::Vector3 center = follow ? follow->get_global_position() : target_xf.origin;
        target_xf.origin = center + dir * orbit_radius_;
        if ((center - target_xf.origin).length_squared() > 1e-6f) {
            target_xf.basis = godot::Basis::looking_at((center - target_xf.origin).normalized(), godot::Vector3(0.0f, 1.0f, 0.0f));
        }
    } else if (rig_mode_ == RIG_SPLINE_RAIL) {
        SplineNode3D *spline_node = (!rail_spline_node_path_.is_empty() && is_inside_tree())
            ? godot::Object::cast_to<SplineNode3D>(get_node_or_null(rail_spline_node_path_))
            : nullptr;
        godot::Ref<Spline3DResource> sp = rail_spline_;
        if (!sp.is_valid() && spline_node) {
            sp = spline_node->get_spline();
        }
        if (sp.is_valid() && sp->get_point_count() >= 2) {
            const godot::Transform3D space_xf = spline_node
                ? spline_node->get_global_transform()
                : (is_inside_tree() ? get_global_transform() : godot::Transform3D());

            if (rail_auto_project_follow_target_ && follow) {
                const godot::Vector3 local_target = space_xf.affine_inverse().xform(follow->get_global_position());
                rail_percent_ = static_cast<float>(sp->get_closest_percent_on_spline(local_target, 12, true));
            } else if (std::abs(rail_speed_) > 1e-6f && dt > 0.0f) {
                rail_percent_ += rail_speed_ * dt;
                if (rail_loop_) {
                    rail_percent_ = rail_percent_ - std::floor(rail_percent_);
                } else {
                    rail_percent_ = std::clamp(rail_percent_, 0.0f, 1.0f);
                }
            }

            if (rail_use_bishop_frames_) {
                const godot::Transform3D local_xf = sp->get_transform_at_percent(rail_percent_, true);
                target_xf = space_xf * local_xf;
            } else {
                const godot::Vector3 local_pos = sp->sample(rail_percent_, true);
                target_xf.origin = space_xf.xform(local_pos);
            }
        } else if (spline_node) {
            target_xf = spline_node->get_global_transform() * spline_node->get_current_transform_on_spline();
        }
    }

    if (look_at) {
        const godot::Vector3 to_target = look_at->get_global_position() - target_xf.origin;
        if (to_target.length_squared() > 1e-6f) {
            target_xf.basis = godot::Basis::looking_at(to_target.normalized(), godot::Vector3(0.0f, 1.0f, 0.0f));
        }
    }

    if (!has_evaluated_once_ || dt <= 0.0f) {
        evaluated_transform_ = target_xf;
        has_evaluated_once_  = true;
    } else {
        if (position_damping_ > 0.0f) {
            const float alpha = 1.0f - std::exp(-position_damping_ * dt);
            evaluated_transform_.origin = evaluated_transform_.origin.lerp(target_xf.origin, alpha);
        } else {
            evaluated_transform_.origin = target_xf.origin;
        }
        if (rotation_damping_ > 0.0f) {
            const float alpha = 1.0f - std::exp(-rotation_damping_ * dt);
            const godot::Quaternion q0 = evaluated_transform_.basis.get_rotation_quaternion().normalized();
            const godot::Quaternion q1 = target_xf.basis.get_rotation_quaternion().normalized();
            evaluated_transform_.basis = godot::Basis(q0.slerp(q1, alpha));
        } else {
            evaluated_transform_.basis = target_xf.basis;
        }
    }

    return evaluated_transform_;
}

core::CameraRigStatePOD CameraRig3D::build_rig_state_pod(bool p_is_xr_active) const noexcept {
    core::CameraRigStatePOD pod{};
    const godot::Transform3D &xf = evaluated_transform_;
    pod.position[0] = static_cast<float>(xf.origin.x);
    pod.position[1] = static_cast<float>(xf.origin.y);
    pod.position[2] = static_cast<float>(xf.origin.z);

    const godot::Quaternion q = xf.basis.get_rotation_quaternion().normalized();
    pod.rotation_xyzw[0] = static_cast<float>(q.x);
    pod.rotation_xyzw[1] = static_cast<float>(q.y);
    pod.rotation_xyzw[2] = static_cast<float>(q.z);
    pod.rotation_xyzw[3] = static_cast<float>(q.w);

    pod.fov_deg       = lens_profile_.is_valid() ? lens_profile_->get_fov() : fov_;
    pod.near_plane    = lens_profile_.is_valid() ? lens_profile_->get_near_plane() : near_plane_;
    pod.far_plane     = lens_profile_.is_valid() ? lens_profile_->get_far_plane() : far_plane_;
    pod.weight        = blend_weight_;
    pod.shake_trauma  = shake_trauma_;
    pod.priority      = priority_;
    pod.shake_seed_lo = shake_seed_;
    pod.comfort_mode  = static_cast<uint8_t>(xr_comfort_mode_);
    pod.rig_mode      = static_cast<uint8_t>(rig_mode_);

    uint32_t f = 0u;
    if (active_) f |= core::camera_rig_flags::ACTIVE;
    if (p_is_xr_active) f |= core::camera_rig_flags::XR_ACTIVE;
    if (rail_use_bishop_frames_) f |= core::camera_rig_flags::USE_BISHOP_FRAMES;
    if (rail_auto_project_follow_target_) f |= core::camera_rig_flags::AUTO_PROJECT_RAIL;
    if (shake_trauma_ > 1e-4f) f |= core::camera_rig_flags::ENABLE_SHAKE;
    pod.flags = f;

    return pod;
}

} // namespace ideam::godot_ext
