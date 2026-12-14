#include "godot/vfx/data_oriented_vfx.h"

#include "godot/tools/tool_registry.h"
#include "godot/vfx/vfx_field_volume_3d.h"
#include "godot/vfx/vfx_particle_emitter_3d.h"
#include "godot/vfx/vfx_particle_streaming_handler.h"
#include "godot/vfx/vfx_trail_ribbon_3d.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <algorithm>

namespace ideam::godot_ext {

godot::ObjectID DataOrientedVFX::active_singleton_id_;

namespace {

template <typename T_Node>
void gather_vfx_nodes(godot::Node *p_root, std::vector<T_Node *> &r_out) {
    if (!p_root) {
        return;
    }
    if (auto *casted = godot::Object::cast_to<T_Node>(p_root)) {
        r_out.push_back(casted);
    }
    const int count = p_root->get_child_count();
    for (int i = 0; i < count; ++i) {
        gather_vfx_nodes(p_root->get_child(i), r_out);
    }
}

bool contains_vfx_id(const std::vector<godot::ObjectID> &p_vec, godot::ObjectID p_id) noexcept {
    return std::find(p_vec.begin(), p_vec.end(), p_id) != p_vec.end();
}

void erase_vfx_id(std::vector<godot::ObjectID> &r_vec, godot::ObjectID p_id) noexcept {
    r_vec.erase(std::remove(r_vec.begin(), r_vec.end(), p_id), r_vec.end());
}

} // namespace

DataOrientedVFX::~DataOrientedVFX() {
    if (active_singleton_id_ == godot::ObjectID(get_instance_id())) {
        active_singleton_id_ = godot::ObjectID();
    }
}

DataOrientedVFX *DataOrientedVFX::get_active_coordinator() noexcept {
    if (!active_singleton_id_.is_valid()) {
        return nullptr;
    }
    return godot::Object::cast_to<DataOrientedVFX>(godot::ObjectDB::get_instance(active_singleton_id_));
}

void DataOrientedVFX::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_auto_process", "enabled"), &DataOrientedVFX::set_auto_process);
    ClassDB::bind_method(D_METHOD("get_auto_process"), &DataOrientedVFX::get_auto_process);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_process"), "set_auto_process", "get_auto_process");

    ClassDB::bind_method(D_METHOD("set_viewer_camera_path", "path"), &DataOrientedVFX::set_viewer_camera_path);
    ClassDB::bind_method(D_METHOD("get_viewer_camera_path"), &DataOrientedVFX::get_viewer_camera_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "viewer_camera_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Camera3D"), "set_viewer_camera_path", "get_viewer_camera_path");

    ClassDB::bind_method(D_METHOD("set_global_time_scale", "scale"), &DataOrientedVFX::set_global_time_scale);
    ClassDB::bind_method(D_METHOD("get_global_time_scale"), &DataOrientedVFX::get_global_time_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "global_time_scale", PROPERTY_HINT_RANGE, "0.0,10.0,0.05,or_greater"), "set_global_time_scale", "get_global_time_scale");

    ClassDB::bind_method(D_METHOD("set_enable_streaming_sync", "enable"), &DataOrientedVFX::set_enable_streaming_sync);
    ClassDB::bind_method(D_METHOD("get_enable_streaming_sync"), &DataOrientedVFX::get_enable_streaming_sync);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enable_streaming_sync"), "set_enable_streaming_sync", "get_enable_streaming_sync");

    ClassDB::bind_method(D_METHOD("register_field_volume", "field"), &DataOrientedVFX::register_field_volume);
    ClassDB::bind_method(D_METHOD("unregister_field_volume", "field"), &DataOrientedVFX::unregister_field_volume);
    ClassDB::bind_method(D_METHOD("register_emitter", "emitter"), &DataOrientedVFX::register_emitter);
    ClassDB::bind_method(D_METHOD("unregister_emitter", "emitter"), &DataOrientedVFX::unregister_emitter);
    ClassDB::bind_method(D_METHOD("register_trail_ribbon", "ribbon"), &DataOrientedVFX::register_trail_ribbon);
    ClassDB::bind_method(D_METHOD("unregister_trail_ribbon", "ribbon"), &DataOrientedVFX::unregister_trail_ribbon);

    ClassDB::bind_method(D_METHOD("step_batch", "delta"), &DataOrientedVFX::step_batch);
    ClassDB::bind_method(D_METHOD("sample_combined_field_velocity", "world_pos"), &DataOrientedVFX::sample_combined_field_velocity);
    ClassDB::bind_method(D_METHOD("get_telemetry"), &DataOrientedVFX::get_telemetry);
    ClassDB::bind_method(D_METHOD("get_streaming_stats"), &DataOrientedVFX::get_streaming_stats);
}

void DataOrientedVFX::_enter_tree() {
    if (!godot::Engine::get_singleton()->is_editor_hint() || !active_singleton_id_.is_valid()) {
        active_singleton_id_ = godot::ObjectID(get_instance_id());
    }
    VfxParticleStreamingHandler::get_singleton().bind_data_oriented_vfx(this);
    set_process(auto_process_);
}

void DataOrientedVFX::_exit_tree() {
    if (VfxParticleStreamingHandler::get_singleton().get_bound_data_oriented_vfx() == this) {
        VfxParticleStreamingHandler::get_singleton().bind_data_oriented_vfx(nullptr);
    }
    for (const godot::ObjectID &id : registered_field_ids_) {
        if (auto *f = godot::Object::cast_to<VfxFieldVolume3D>(godot::ObjectDB::get_instance(id))) {
            f->set_coordinator_managed(false);
        }
    }
    for (const godot::ObjectID &id : registered_emitter_ids_) {
        if (auto *e = godot::Object::cast_to<VfxParticleEmitter3D>(godot::ObjectDB::get_instance(id))) {
            e->set_coordinator_managed(false);
        }
    }
    for (const godot::ObjectID &id : registered_ribbon_ids_) {
        if (auto *r = godot::Object::cast_to<VfxTrailRibbon3D>(godot::ObjectDB::get_instance(id))) {
            r->set_coordinator_managed(false);
        }
    }
    registered_field_ids_.clear();
    registered_emitter_ids_.clear();
    registered_ribbon_ids_.clear();
    dod_.clear();

    if (active_singleton_id_ == godot::ObjectID(get_instance_id())) {
        active_singleton_id_ = godot::ObjectID();
    }
    is_ready_ = false;
}

void DataOrientedVFX::_ready() {
    is_ready_ = true;
    set_process(auto_process_);

    if (godot::Node *parent = get_parent()) {
        std::vector<VfxFieldVolume3D *> fields;
        std::vector<VfxParticleEmitter3D *> emitters;
        std::vector<VfxTrailRibbon3D *> ribbons;
        gather_vfx_nodes(parent, fields);
        gather_vfx_nodes(parent, emitters);
        gather_vfx_nodes(parent, ribbons);
        for (VfxFieldVolume3D *f : fields) register_field_volume(f);
        for (VfxParticleEmitter3D *e : emitters) register_emitter(e);
        for (VfxTrailRibbon3D *r : ribbons) register_trail_ribbon(r);
    }
}

void DataOrientedVFX::_process(double p_delta) {
    if (!auto_process_ || !is_ready_) {
        return;
    }
    (void)step_batch(static_cast<float>(p_delta));
}

void DataOrientedVFX::set_auto_process(bool p_enabled) {
    auto_process_ = p_enabled;
    if (is_inside_tree()) {
        set_process(auto_process_);
    }
}

void DataOrientedVFX::set_viewer_camera_path(const godot::NodePath &p_path) { viewer_camera_path_ = p_path; }
void DataOrientedVFX::set_global_time_scale(float p_scale) { global_time_scale_ = std::max(0.0f, p_scale); }
void DataOrientedVFX::set_enable_streaming_sync(bool p_enable) { enable_streaming_sync_ = p_enable; }

bool DataOrientedVFX::register_field_volume(VfxFieldVolume3D *p_field) {
    if (!p_field) return false;
    const godot::ObjectID id(p_field->get_instance_id());
    if (!contains_vfx_id(registered_field_ids_, id)) {
        registered_field_ids_.push_back(id);
    }
    p_field->set_coordinator_managed(true);
    return true;
}

void DataOrientedVFX::unregister_field_volume(VfxFieldVolume3D *p_field) {
    if (!p_field) return;
    erase_vfx_id(registered_field_ids_, godot::ObjectID(p_field->get_instance_id()));
    p_field->set_coordinator_managed(false);
}

bool DataOrientedVFX::register_emitter(VfxParticleEmitter3D *p_emitter) {
    if (!p_emitter) return false;
    const godot::ObjectID id(p_emitter->get_instance_id());
    if (!contains_vfx_id(registered_emitter_ids_, id)) {
        registered_emitter_ids_.push_back(id);
    }
    p_emitter->set_coordinator_managed(true);
    return true;
}

void DataOrientedVFX::unregister_emitter(VfxParticleEmitter3D *p_emitter) {
    if (!p_emitter) return;
    erase_vfx_id(registered_emitter_ids_, godot::ObjectID(p_emitter->get_instance_id()));
    p_emitter->set_coordinator_managed(false);
}

bool DataOrientedVFX::register_trail_ribbon(VfxTrailRibbon3D *p_ribbon) {
    if (!p_ribbon) return false;
    const godot::ObjectID id(p_ribbon->get_instance_id());
    if (!contains_vfx_id(registered_ribbon_ids_, id)) {
        registered_ribbon_ids_.push_back(id);
    }
    p_ribbon->set_coordinator_managed(true);
    return true;
}

void DataOrientedVFX::unregister_trail_ribbon(VfxTrailRibbon3D *p_ribbon) {
    if (!p_ribbon) return;
    erase_vfx_id(registered_ribbon_ids_, godot::ObjectID(p_ribbon->get_instance_id()));
    p_ribbon->set_coordinator_managed(false);
}

void DataOrientedVFX::_prune_stale_ids() {
    auto prune = [](std::vector<godot::ObjectID> &r_vec) {
        r_vec.erase(
            std::remove_if(r_vec.begin(), r_vec.end(), [](const godot::ObjectID &p_id) {
                return !p_id.is_valid() || godot::ObjectDB::get_instance(p_id) == nullptr;
            }),
            r_vec.end()
        );
    };
    prune(registered_field_ids_);
    prune(registered_emitter_ids_);
    prune(registered_ribbon_ids_);
}

godot::Vector3 DataOrientedVFX::_resolve_viewer_position() const {
    if (!viewer_camera_path_.is_empty() && is_inside_tree()) {
        if (auto *cam = godot::Object::cast_to<godot::Camera3D>(get_node_or_null(viewer_camera_path_))) {
            return cam->get_global_position();
        }
    }
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName("ideam.cinematography.query"))) {
        if (hook->invoke) {
            const godot::Variant pose_v = hook->invoke(godot::StringName("get_active_pose"), godot::Dictionary());
            if (pose_v.get_type() == godot::Variant::TRANSFORM3D) {
                const godot::Transform3D xf = pose_v;
                return xf.origin;
            }
        }
    }
    if (is_inside_tree()) {
        if (godot::Viewport *vp = get_viewport()) {
            if (godot::Camera3D *cam = vp->get_camera_3d()) {
                return cam->get_global_position();
            }
        }
    }
    return godot::Vector3(0.0f, 5.0f, 10.0f);
}

int32_t DataOrientedVFX::step_batch(float p_delta) {
    _prune_stale_ids();

    const float dt = std::max(0.0f, p_delta) * global_time_scale_;
    uint32_t field_voxels = 0u;
    for (const godot::ObjectID &id : registered_field_ids_) {
        if (auto *f = godot::Object::cast_to<VfxFieldVolume3D>(godot::ObjectDB::get_instance(id))) {
            if (f->is_enabled()) {
                if (f->get_auto_animate()) {
                    f->rebuild_field(dt);
                }
                field_voxels += static_cast<uint32_t>(f->get_voxel_count());
            }
        }
    }

    uint32_t total_active  = 0u;
    uint32_t total_spawned = 0u;
    uint32_t total_expired = 0u;
    uint32_t total_gpu     = 0u;
    for (const godot::ObjectID &id : registered_emitter_ids_) {
        if (auto *e = godot::Object::cast_to<VfxParticleEmitter3D>(godot::ObjectDB::get_instance(id))) {
            if (e->is_enabled()) {
                total_active += static_cast<uint32_t>(e->step_simulation_with_dod(dt, &dod_));
                total_spawned += e->get_last_spawned_count();
                total_expired += e->get_last_expired_count();
                total_gpu     += e->get_last_gpu_sub_emits();
            }
        }
    }

    const godot::Vector3 cam_pos = _resolve_viewer_position();
    uint32_t ribbon_verts = 0u;
    for (const godot::ObjectID &id : registered_ribbon_ids_) {
        if (auto *r = godot::Object::cast_to<VfxTrailRibbon3D>(godot::ObjectDB::get_instance(id))) {
            if (r->is_enabled()) {
                if (r->is_emitting()) {
                    godot::Node3D *src = (!r->get_follow_target_path().is_empty())
                        ? godot::Object::cast_to<godot::Node3D>(r->get_node_or_null(r->get_follow_target_path()))
                        : r;
                    if (src) {
                        r->sample_point(src->get_global_position());
                    }
                }
                ribbon_verts += static_cast<uint32_t>(r->rebuild_mesh_with_dod(cam_pos, &dod_));
            }
        }
    }

    auto &tel = dod_.telemetry_mut();
    tel.registered_emitters     = static_cast<uint32_t>(registered_emitter_ids_.size());
    tel.active_particles        = total_active;
    tel.spawned_this_frame      = total_spawned;
    tel.expired_this_frame      = total_expired;
    tel.registered_fields       = static_cast<uint32_t>(registered_field_ids_.size());
    tel.active_field_voxels     = field_voxels;
    tel.registered_ribbons      = static_cast<uint32_t>(registered_ribbon_ids_.size());
    tel.emitted_ribbon_vertices = ribbon_verts;
    tel.streamed_vfx_cells      = enable_streaming_sync_
        ? VfxParticleStreamingHandler::get_singleton().get_total_resident_cell_count()
        : 0u;
    tel.gpu_sub_emissions       = total_gpu;
    tel.frame_counter++;

    return static_cast<int32_t>(total_active + ribbon_verts);
}

godot::Vector3 DataOrientedVFX::sample_combined_field_velocity(const godot::Vector3 &p_world_pos) {
    _prune_stale_ids();
    godot::Vector3 sum;
    for (const godot::ObjectID &id : registered_field_ids_) {
        if (auto *f = godot::Object::cast_to<VfxFieldVolume3D>(godot::ObjectDB::get_instance(id))) {
            if (f->is_enabled()) {
                sum += f->sample_velocity(p_world_pos);
            }
        }
    }
    return sum;
}

godot::Dictionary DataOrientedVFX::get_telemetry() {
    _prune_stale_ids();
    const auto &t = dod_.get_telemetry();
    godot::Dictionary d;
    d["registered_emitters"]     = t.registered_emitters;
    d["active_particles"]        = t.active_particles;
    d["spawned_this_frame"]      = t.spawned_this_frame;
    d["expired_this_frame"]      = t.expired_this_frame;
    d["registered_fields"]       = t.registered_fields;
    d["active_field_voxels"]     = t.active_field_voxels;
    d["registered_ribbons"]      = t.registered_ribbons;
    d["emitted_ribbon_vertices"] = t.emitted_ribbon_vertices;
    d["streamed_vfx_cells"]      = t.streamed_vfx_cells;
    d["gpu_sub_emissions"]       = t.gpu_sub_emissions;
    d["frame_counter"]           = t.frame_counter;
    return d;
}

godot::Dictionary DataOrientedVFX::get_streaming_stats() const {
    return VfxParticleStreamingHandler::get_singleton().get_stats();
}

} // namespace ideam::godot_ext
