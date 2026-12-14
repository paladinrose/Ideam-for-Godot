#include "godot/cinematography/data_oriented_cinematography.h"

#include "godot/cinematography/camera_rig_3d.h"
#include "godot/cinematography/layered_camera_rig_3d.h"
#include "godot/cinematography/shadow_node_3d.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/xr_interface.hpp>
#include <godot_cpp/classes/xr_origin3d.hpp>
#include <godot_cpp/classes/xr_server.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

godot::ObjectID DataOrientedCinematography::active_singleton_id_;

namespace {

template <typename T_Node>
void gather_matching_nodes(godot::Node *p_root, std::vector<T_Node *> &r_out) {
    if (!p_root) {
        return;
    }
    if (auto *casted = godot::Object::cast_to<T_Node>(p_root)) {
        r_out.push_back(casted);
    }
    const int count = p_root->get_child_count();
    for (int i = 0; i < count; ++i) {
        gather_matching_nodes(p_root->get_child(i), r_out);
    }
}

bool contains_id(const std::vector<godot::ObjectID> &p_vec, godot::ObjectID p_id) noexcept {
    return std::find(p_vec.begin(), p_vec.end(), p_id) != p_vec.end();
}

void erase_id(std::vector<godot::ObjectID> &r_vec, godot::ObjectID p_id) noexcept {
    r_vec.erase(std::remove(r_vec.begin(), r_vec.end(), p_id), r_vec.end());
}

} // namespace

DataOrientedCinematography::~DataOrientedCinematography() {
    if (active_singleton_id_ == godot::ObjectID(get_instance_id())) {
        active_singleton_id_ = godot::ObjectID();
    }
}

DataOrientedCinematography *DataOrientedCinematography::get_active_coordinator() noexcept {
    if (!active_singleton_id_.is_valid()) {
        return nullptr;
    }
    return godot::Object::cast_to<DataOrientedCinematography>(godot::ObjectDB::get_instance(active_singleton_id_));
}

void DataOrientedCinematography::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_auto_process", "enabled"), &DataOrientedCinematography::set_auto_process);
    ClassDB::bind_method(D_METHOD("get_auto_process"), &DataOrientedCinematography::get_auto_process);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_process"), "set_auto_process", "get_auto_process");

    ClassDB::bind_method(D_METHOD("set_output_camera_path", "path"), &DataOrientedCinematography::set_output_camera_path);
    ClassDB::bind_method(D_METHOD("get_output_camera_path"), &DataOrientedCinematography::get_output_camera_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "output_camera_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Camera3D"), "set_output_camera_path", "get_output_camera_path");

    ClassDB::bind_method(D_METHOD("set_output_xr_origin_path", "path"), &DataOrientedCinematography::set_output_xr_origin_path);
    ClassDB::bind_method(D_METHOD("get_output_xr_origin_path"), &DataOrientedCinematography::get_output_xr_origin_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "output_xr_origin_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "XROrigin3D"), "set_output_xr_origin_path", "get_output_xr_origin_path");

    ClassDB::bind_method(D_METHOD("set_blend_ease", "ease"), &DataOrientedCinematography::set_blend_ease);
    ClassDB::bind_method(D_METHOD("get_blend_ease"), &DataOrientedCinematography::get_blend_ease);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "blend_ease", PROPERTY_HINT_ENUM, "Linear:0,Smoothstep:1,Cubic In/Out:2,Exponential:3"), "set_blend_ease", "get_blend_ease");

    ClassDB::bind_method(D_METHOD("set_blend_speed", "speed"), &DataOrientedCinematography::set_blend_speed);
    ClassDB::bind_method(D_METHOD("get_blend_speed"), &DataOrientedCinematography::get_blend_speed);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "blend_speed", PROPERTY_HINT_RANGE, "0.0,60.0,0.1,or_greater"), "set_blend_speed", "get_blend_speed");

    ClassDB::bind_method(D_METHOD("set_auto_detect_xr", "auto_detect"), &DataOrientedCinematography::set_auto_detect_xr);
    ClassDB::bind_method(D_METHOD("get_auto_detect_xr"), &DataOrientedCinematography::get_auto_detect_xr);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_detect_xr"), "set_auto_detect_xr", "get_auto_detect_xr");

    ClassDB::bind_method(D_METHOD("set_enforce_xr_comfort", "enforce"), &DataOrientedCinematography::set_enforce_xr_comfort);
    ClassDB::bind_method(D_METHOD("get_enforce_xr_comfort"), &DataOrientedCinematography::get_enforce_xr_comfort);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enforce_xr_comfort"), "set_enforce_xr_comfort", "get_enforce_xr_comfort");

    ClassDB::bind_method(D_METHOD("register_shadow_node", "node"), &DataOrientedCinematography::register_shadow_node);
    ClassDB::bind_method(D_METHOD("unregister_shadow_node", "node"), &DataOrientedCinematography::unregister_shadow_node);
    ClassDB::bind_method(D_METHOD("register_layered_rig", "rig"), &DataOrientedCinematography::register_layered_rig);
    ClassDB::bind_method(D_METHOD("unregister_layered_rig", "rig"), &DataOrientedCinematography::unregister_layered_rig);
    ClassDB::bind_method(D_METHOD("register_camera_rig", "rig"), &DataOrientedCinematography::register_camera_rig);
    ClassDB::bind_method(D_METHOD("unregister_camera_rig", "rig"), &DataOrientedCinematography::unregister_camera_rig);

    ClassDB::bind_method(D_METHOD("step_batch", "delta"), &DataOrientedCinematography::step_batch);
    ClassDB::bind_method(D_METHOD("is_xr_active"), &DataOrientedCinematography::is_xr_active);
    ClassDB::bind_method(D_METHOD("get_active_camera"), &DataOrientedCinematography::get_active_camera);
    ClassDB::bind_method(D_METHOD("get_active_frustum_planes"), &DataOrientedCinematography::get_active_frustum_planes);
    ClassDB::bind_method(D_METHOD("get_active_camera_pose"), &DataOrientedCinematography::get_active_camera_pose);
    ClassDB::bind_method(D_METHOD("get_telemetry"), &DataOrientedCinematography::get_telemetry);

    BIND_ENUM_CONSTANT(EASE_LINEAR);
    BIND_ENUM_CONSTANT(EASE_SMOOTHSTEP);
    BIND_ENUM_CONSTANT(EASE_CUBIC_IN_OUT);
    BIND_ENUM_CONSTANT(EASE_EXPONENTIAL);
}

void DataOrientedCinematography::_enter_tree() {
    if (!godot::Engine::get_singleton()->is_editor_hint() || !active_singleton_id_.is_valid()) {
        active_singleton_id_ = godot::ObjectID(get_instance_id());
    }
    set_process(auto_process_);
}

void DataOrientedCinematography::_exit_tree() {
    for (const godot::ObjectID &id : registered_shadow_ids_) {
        if (auto *sh = godot::Object::cast_to<ShadowNode3D>(godot::ObjectDB::get_instance(id))) {
            sh->set_coordinator_managed(false);
        }
    }
    for (const godot::ObjectID &id : registered_layered_ids_) {
        if (auto *lr = godot::Object::cast_to<LayeredCameraRig3D>(godot::ObjectDB::get_instance(id))) {
            lr->set_coordinator_managed(false);
        }
    }
    registered_shadow_ids_.clear();
    registered_layered_ids_.clear();
    registered_rig_ids_.clear();
    dod_.clear();

    if (active_singleton_id_ == godot::ObjectID(get_instance_id())) {
        active_singleton_id_ = godot::ObjectID();
    }
    is_ready_ = false;
}

void DataOrientedCinematography::_ready() {
    is_ready_ = true;
    set_process(auto_process_);

    if (godot::Node *parent = get_parent()) {
        std::vector<ShadowNode3D *> shadows;
        std::vector<LayeredCameraRig3D *> layereds;
        std::vector<CameraRig3D *> rigs;
        gather_matching_nodes(parent, shadows);
        gather_matching_nodes(parent, layereds);
        gather_matching_nodes(parent, rigs);
        for (ShadowNode3D *s : shadows) register_shadow_node(s);
        for (LayeredCameraRig3D *l : layereds) register_layered_rig(l);
        for (CameraRig3D *r : rigs) register_camera_rig(r);
    }
}

void DataOrientedCinematography::_process(double p_delta) {
    if (!auto_process_ || !is_ready_) {
        return;
    }
    (void)step_batch(static_cast<float>(p_delta));
}

void DataOrientedCinematography::set_auto_process(bool p_enabled) {
    auto_process_ = p_enabled;
    if (is_inside_tree()) {
        set_process(auto_process_);
    }
}

void DataOrientedCinematography::set_output_camera_path(const godot::NodePath &p_path) { output_camera_path_ = p_path; }
void DataOrientedCinematography::set_output_xr_origin_path(const godot::NodePath &p_path) { output_xr_origin_path_ = p_path; }
void DataOrientedCinematography::set_blend_ease(int32_t p_ease) { blend_ease_ = std::clamp<int32_t>(p_ease, 0, 3); }
void DataOrientedCinematography::set_blend_speed(float p_speed) { blend_speed_ = std::max(0.0f, p_speed); }
void DataOrientedCinematography::set_auto_detect_xr(bool p_auto) { auto_detect_xr_ = p_auto; }
void DataOrientedCinematography::set_enforce_xr_comfort(bool p_enforce) { enforce_xr_comfort_ = p_enforce; }

bool DataOrientedCinematography::register_shadow_node(ShadowNode3D *p_node) {
    if (!p_node) {
        return false;
    }
    const godot::ObjectID id(p_node->get_instance_id());
    if (!contains_id(registered_shadow_ids_, id)) {
        registered_shadow_ids_.push_back(id);
    }
    p_node->set_coordinator_managed(true);
    return true;
}

void DataOrientedCinematography::unregister_shadow_node(ShadowNode3D *p_node) {
    if (!p_node) {
        return;
    }
    erase_id(registered_shadow_ids_, godot::ObjectID(p_node->get_instance_id()));
    p_node->set_coordinator_managed(false);
}

bool DataOrientedCinematography::register_layered_rig(LayeredCameraRig3D *p_rig) {
    if (!p_rig) {
        return false;
    }
    const godot::ObjectID id(p_rig->get_instance_id());
    if (!contains_id(registered_layered_ids_, id)) {
        registered_layered_ids_.push_back(id);
    }
    p_rig->set_coordinator_managed(true);
    return true;
}

void DataOrientedCinematography::unregister_layered_rig(LayeredCameraRig3D *p_rig) {
    if (!p_rig) {
        return;
    }
    erase_id(registered_layered_ids_, godot::ObjectID(p_rig->get_instance_id()));
    p_rig->set_coordinator_managed(false);
}

bool DataOrientedCinematography::register_camera_rig(CameraRig3D *p_rig) {
    if (!p_rig) {
        return false;
    }
    const godot::ObjectID id(p_rig->get_instance_id());
    if (!contains_id(registered_rig_ids_, id)) {
        registered_rig_ids_.push_back(id);
    }
    return true;
}

void DataOrientedCinematography::unregister_camera_rig(CameraRig3D *p_rig) {
    if (!p_rig) {
        return;
    }
    erase_id(registered_rig_ids_, godot::ObjectID(p_rig->get_instance_id()));
}

void DataOrientedCinematography::_prune_stale_ids() {
    auto prune = [](std::vector<godot::ObjectID> &r_vec) {
        r_vec.erase(
            std::remove_if(r_vec.begin(), r_vec.end(), [](const godot::ObjectID &p_id) {
                return !p_id.is_valid() || godot::ObjectDB::get_instance(p_id) == nullptr;
            }),
            r_vec.end()
        );
    };
    prune(registered_shadow_ids_);
    prune(registered_layered_ids_);
    prune(registered_rig_ids_);
}

bool DataOrientedCinematography::is_xr_active() const {
    if (!auto_detect_xr_) {
        return false;
    }
    if (godot::XRServer *xrs = godot::XRServer::get_singleton()) {
        const godot::Ref<godot::XRInterface> iface = xrs->get_primary_interface();
        return iface.is_valid() && iface->is_initialized();
    }
    return false;
}

godot::Camera3D *DataOrientedCinematography::get_active_camera() const {
    if (!output_camera_path_.is_empty() && is_inside_tree()) {
        if (auto *cam = godot::Object::cast_to<godot::Camera3D>(get_node_or_null(output_camera_path_))) {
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

void DataOrientedCinematography::_capture_active_frustum(godot::Camera3D *p_cam) {
    if (!p_cam) {
        return;
    }
    core::CameraFrustumPOD f{};
    const godot::Transform3D xf = p_cam->get_global_transform();
    const godot::Vector3 fwd = (-xf.basis.get_column(2)).normalized();
    f.origin[0]    = static_cast<float>(xf.origin.x);
    f.origin[1]    = static_cast<float>(xf.origin.y);
    f.origin[2]    = static_cast<float>(xf.origin.z);
    f.forward[0]   = static_cast<float>(fwd.x);
    f.forward[1]   = static_cast<float>(fwd.y);
    f.forward[2]   = static_cast<float>(fwd.z);
    f.near_plane   = p_cam->get_near();
    f.far_plane    = p_cam->get_far();

    const godot::TypedArray<godot::Plane> planes = p_cam->get_frustum();
    const int count = std::min<int>(6, planes.size());
    for (int i = 0; i < count; ++i) {
        const godot::Plane pl = planes[i];
        f.plane_nx[i] = static_cast<float>(pl.normal.x);
        f.plane_ny[i] = static_cast<float>(pl.normal.y);
        f.plane_nz[i] = static_cast<float>(pl.normal.z);
        f.plane_d[i]  = static_cast<float>(pl.d);
    }
    dod_.set_active_frustum(f);
}

int32_t DataOrientedCinematography::step_batch(float p_delta) {
    _prune_stale_ids();

    const float dt = std::max(0.0f, p_delta);
    clock_sec_ += static_cast<double>(dt);

    const bool xr_active = is_xr_active();
    uint32_t xr_views = 1u;
    if (xr_active) {
        if (godot::XRServer *xrs = godot::XRServer::get_singleton()) {
            const godot::Ref<godot::XRInterface> iface = xrs->get_primary_interface();
            if (iface.is_valid()) {
                xr_views = std::max<uint32_t>(1u, iface->get_view_count());
            }
        }
    }

    int32_t writes = 0;

    // 1. Evaluate virtual CameraRig3Ds and blend into active output Camera3D / XROrigin3D
    dod_.camera_rigs().clear();
    std::vector<CameraRig3D *> active_rig_ptrs;
    active_rig_ptrs.reserve(registered_rig_ids_.size());
    for (const godot::ObjectID &id : registered_rig_ids_) {
        if (auto *rig = godot::Object::cast_to<CameraRig3D>(godot::ObjectDB::get_instance(id))) {
            (void)rig->evaluate_rig(dt);
            if (rig->is_active() && rig->get_blend_weight() > 1e-5f) {
                dod_.camera_rigs().push_back(rig->build_rig_state_pod(xr_active && enforce_xr_comfort_));
                active_rig_ptrs.push_back(rig);
            }
        }
    }

    core::CameraRigStatePOD blended{};
    if (dod_.blend_camera_rigs(static_cast<float>(clock_sec_), xr_active && enforce_xr_comfort_, blended)) {
        const godot::Quaternion q(
            blended.rotation_xyzw[0],
            blended.rotation_xyzw[1],
            blended.rotation_xyzw[2],
            blended.rotation_xyzw[3]
        );
        godot::Transform3D target_pose(
            godot::Basis(q.normalized()),
            godot::Vector3(blended.position[0], blended.position[1], blended.position[2])
        );

        if (!has_blended_pose_ || blend_speed_ <= 0.0f || dt <= 0.0f) {
            active_camera_pose_ = target_pose;
            has_blended_pose_   = true;
        } else {
            const float raw_t = std::clamp(blend_speed_ * dt, 0.0f, 1.0f);
            const float t = core::cinematography::eval_camera_ease(raw_t, static_cast<core::CameraBlendEase>(blend_ease_));
            active_camera_pose_.origin = active_camera_pose_.origin.lerp(target_pose.origin, t);
            const godot::Quaternion q0 = active_camera_pose_.basis.get_rotation_quaternion().normalized();
            const godot::Quaternion q1 = target_pose.basis.get_rotation_quaternion().normalized();
            active_camera_pose_.basis = godot::Basis(q0.slerp(q1, t));
        }

        if (xr_active && !output_xr_origin_path_.is_empty() && is_inside_tree()) {
            if (auto *xr_org = godot::Object::cast_to<godot::XROrigin3D>(get_node_or_null(output_xr_origin_path_))) {
                xr_org->set_global_transform(active_camera_pose_);
                ++writes;
            }
        } else if (!output_camera_path_.is_empty() && is_inside_tree()) {
            if (auto *out_cam = godot::Object::cast_to<godot::Camera3D>(get_node_or_null(output_camera_path_))) {
                out_cam->set_global_transform(active_camera_pose_);
                out_cam->set_fov(blended.fov_deg);
                out_cam->set_near(blended.near_plane);
                out_cam->set_far(blended.far_plane);
                ++writes;
            }
        }
    }

    // 2. Batch-evaluate all registered ShadowNode3D instances via CinematographyDOD
    std::vector<ShadowNode3D *> staged_shadows;
    staged_shadows.reserve(registered_shadow_ids_.size());
    dod_.shadow_inputs().clear();
    dod_.shadow_configs().clear();
    for (const godot::ObjectID &id : registered_shadow_ids_) {
        if (auto *sh = godot::Object::cast_to<ShadowNode3D>(godot::ObjectDB::get_instance(id))) {
            core::ShadowTransformInputPOD in_pod{};
            core::ShadowTransformConfigPOD cfg_pod{};
            if (sh->stage_for_dod(static_cast<uint32_t>(staged_shadows.size()), in_pod, cfg_pod)) {
                dod_.shadow_inputs().push_back(in_pod);
                dod_.shadow_configs().push_back(cfg_pod);
                staged_shadows.push_back(sh);
            }
        }
    }
    const size_t sh_count = staged_shadows.size();
    dod_.shadow_prev_outputs().resize(sh_count);
    dod_.shadow_outputs().resize(sh_count);
    if (sh_count > 0u) {
        const uint32_t dirty = dod_.evaluate_shadows(dt);
        for (size_t i = 0u; i < sh_count; ++i) {
            const auto &out = dod_.shadow_outputs()[i];
            dod_.shadow_prev_outputs()[i] = out;
            staged_shadows[i]->apply_dod_output(out, true);
        }
        writes += static_cast<int32_t>(dirty);
    }

    // 3. Synchronize registered LayeredCameraRig3D instances (after output camera & shadows settle)
    uint32_t stereo_eyes_synced = 0u;
    for (const godot::ObjectID &id : registered_layered_ids_) {
        if (auto *lr = godot::Object::cast_to<LayeredCameraRig3D>(godot::ObjectDB::get_instance(id))) {
            if (lr->is_enabled()) {
                lr->sync_now(dt);
                stereo_eyes_synced += static_cast<uint32_t>(lr->get_active_eye_count());
                ++writes;
            }
        }
    }

    // 4. Snapshot active camera frustum & telemetry
    godot::Camera3D *active_cam = get_active_camera();
    _capture_active_frustum(active_cam);

    auto &tel = dod_.telemetry_mut();
    tel.registered_shadow_nodes = static_cast<uint32_t>(registered_shadow_ids_.size());
    tel.registered_layered_rigs = static_cast<uint32_t>(registered_layered_ids_.size());
    tel.synced_stereo_eyes      = stereo_eyes_synced;
    tel.registered_camera_rigs  = static_cast<uint32_t>(registered_rig_ids_.size());
    tel.active_camera_rigs      = static_cast<uint32_t>(active_rig_ptrs.size());
    tel.xr_stereo_active        = (xr_active && xr_views >= 2u) ? 1u : 0u;
    tel.xr_view_count           = xr_views;
    tel.active_rig_priority     = active_rig_ptrs.empty() ? 0 : blended.priority;
    tel.dominant_fov_deg        = active_cam ? active_cam->get_fov() : blended.fov_deg;
    tel.frame_counter++;

    return writes;
}

godot::TypedArray<godot::Plane> DataOrientedCinematography::get_active_frustum_planes() const {
    godot::TypedArray<godot::Plane> out;
    const auto &f = dod_.get_active_frustum();
    for (int i = 0; i < 6; ++i) {
        out.append(godot::Plane(godot::Vector3(f.plane_nx[i], f.plane_ny[i], f.plane_nz[i]), f.plane_d[i]));
    }
    return out;
}

godot::Dictionary DataOrientedCinematography::get_telemetry() {
    _prune_stale_ids();
    const auto &t = dod_.get_telemetry();
    godot::Dictionary d;
    d["registered_shadow_nodes"] = t.registered_shadow_nodes;
    d["synced_shadow_nodes"]     = t.synced_shadow_nodes;
    d["registered_layered_rigs"] = t.registered_layered_rigs;
    d["synced_stereo_eyes"]      = t.synced_stereo_eyes;
    d["registered_camera_rigs"]  = t.registered_camera_rigs;
    d["active_camera_rigs"]      = t.active_camera_rigs;
    d["xr_stereo_active"]        = t.xr_stereo_active != 0u;
    d["xr_view_count"]           = t.xr_view_count;
    d["active_rig_priority"]     = t.active_rig_priority;
    d["dominant_fov_deg"]        = t.dominant_fov_deg;
    d["frame_counter"]           = t.frame_counter;
    return d;
}

} // namespace ideam::godot_ext
