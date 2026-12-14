#include "godot/vfx/vfx_trail_ribbon_3d.h"

#include "godot/vfx/data_oriented_vfx.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/transform3d.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void VfxTrailRibbon3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &VfxTrailRibbon3D::set_enabled);
    ClassDB::bind_method(D_METHOD("is_enabled"), &VfxTrailRibbon3D::is_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");

    ClassDB::bind_method(D_METHOD("set_emitting", "emitting"), &VfxTrailRibbon3D::set_emitting);
    ClassDB::bind_method(D_METHOD("is_emitting"), &VfxTrailRibbon3D::is_emitting);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "emitting"), "set_emitting", "is_emitting");

    ClassDB::bind_method(D_METHOD("set_auto_process", "auto_process"), &VfxTrailRibbon3D::set_auto_process);
    ClassDB::bind_method(D_METHOD("get_auto_process"), &VfxTrailRibbon3D::get_auto_process);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_process"), "set_auto_process", "get_auto_process");

    ClassDB::bind_method(D_METHOD("set_follow_target_path", "path"), &VfxTrailRibbon3D::set_follow_target_path);
    ClassDB::bind_method(D_METHOD("get_follow_target_path"), &VfxTrailRibbon3D::get_follow_target_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "follow_target_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"), "set_follow_target_path", "get_follow_target_path");

    ClassDB::bind_method(D_METHOD("set_alignment_mode", "mode"), &VfxTrailRibbon3D::set_alignment_mode);
    ClassDB::bind_method(D_METHOD("get_alignment_mode"), &VfxTrailRibbon3D::get_alignment_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "alignment_mode", PROPERTY_HINT_ENUM, "Camera Billboard:0,Velocity Up:1,World Up:2"), "set_alignment_mode", "get_alignment_mode");

    ClassDB::bind_method(D_METHOD("set_history_steps", "steps"), &VfxTrailRibbon3D::set_history_steps);
    ClassDB::bind_method(D_METHOD("get_history_steps"), &VfxTrailRibbon3D::get_history_steps);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "history_steps", PROPERTY_HINT_RANGE, "2,256,1"), "set_history_steps", "get_history_steps");

    ClassDB::bind_method(D_METHOD("set_head_half_width", "width"), &VfxTrailRibbon3D::set_head_half_width);
    ClassDB::bind_method(D_METHOD("get_head_half_width"), &VfxTrailRibbon3D::get_head_half_width);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "head_half_width", PROPERTY_HINT_RANGE, "0.0,10.0,0.01,or_greater"), "set_head_half_width", "get_head_half_width");

    ClassDB::bind_method(D_METHOD("set_tail_half_width", "width"), &VfxTrailRibbon3D::set_tail_half_width);
    ClassDB::bind_method(D_METHOD("get_tail_half_width"), &VfxTrailRibbon3D::get_tail_half_width);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "tail_half_width", PROPERTY_HINT_RANGE, "0.0,10.0,0.01,or_greater"), "set_tail_half_width", "get_tail_half_width");

    ClassDB::bind_method(D_METHOD("set_min_segment_length", "length"), &VfxTrailRibbon3D::set_min_segment_length);
    ClassDB::bind_method(D_METHOD("get_min_segment_length"), &VfxTrailRibbon3D::get_min_segment_length);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_segment_length", PROPERTY_HINT_RANGE, "0.001,2.0,0.005,or_greater"), "set_min_segment_length", "get_min_segment_length");

    ClassDB::bind_method(D_METHOD("set_uv_tile_v", "tile"), &VfxTrailRibbon3D::set_uv_tile_v);
    ClassDB::bind_method(D_METHOD("get_uv_tile_v"), &VfxTrailRibbon3D::get_uv_tile_v);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "uv_tile_v"), "set_uv_tile_v", "get_uv_tile_v");

    ClassDB::bind_method(D_METHOD("set_ribbon_material", "material"), &VfxTrailRibbon3D::set_ribbon_material);
    ClassDB::bind_method(D_METHOD("get_ribbon_material"), &VfxTrailRibbon3D::get_ribbon_material);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "ribbon_material", PROPERTY_HINT_RESOURCE_TYPE, "Material"), "set_ribbon_material", "get_ribbon_material");

    ClassDB::bind_method(D_METHOD("sample_point", "world_pos"), &VfxTrailRibbon3D::sample_point);
    ClassDB::bind_method(D_METHOD("rebuild_mesh", "camera_origin"), &VfxTrailRibbon3D::rebuild_mesh);
    ClassDB::bind_method(D_METHOD("clear_trail"), &VfxTrailRibbon3D::clear_trail);
    ClassDB::bind_method(D_METHOD("get_emitted_vertex_count"), &VfxTrailRibbon3D::get_emitted_vertex_count);

    BIND_ENUM_CONSTANT(ALIGN_CAMERA_BILLBOARD);
    BIND_ENUM_CONSTANT(ALIGN_VELOCITY_UP);
    BIND_ENUM_CONSTANT(ALIGN_WORLD_UP);
}

void VfxTrailRibbon3D::_enter_tree() {
    if (DataOrientedVFX *coord = DataOrientedVFX::get_active_coordinator()) {
        coord->register_trail_ribbon(this);
    }
    _update_process_flag();
}

void VfxTrailRibbon3D::_exit_tree() {
    if (DataOrientedVFX *coord = DataOrientedVFX::get_active_coordinator()) {
        coord->unregister_trail_ribbon(this);
    }
    coordinator_managed_ = false;
}

void VfxTrailRibbon3D::_ready() {
    _ensure_mesh_instance();
    _update_process_flag();
}

void VfxTrailRibbon3D::_process(double p_delta) {
    (void)p_delta;
    if (!enabled_ || !auto_process_ || coordinator_managed_) {
        return;
    }
    godot::Vector3 cam_pos(0.0f, 5.0f, 10.0f);
    if (godot::Viewport *vp = get_viewport()) {
        if (godot::Camera3D *cam = vp->get_camera_3d()) {
            cam_pos = cam->get_global_position();
        }
    }
    if (emitting_) {
        godot::Node3D *src = (!follow_target_path_.is_empty())
            ? godot::Object::cast_to<godot::Node3D>(get_node_or_null(follow_target_path_))
            : this;
        if (src) {
            sample_point(src->get_global_position());
        }
    }
    (void)rebuild_mesh(cam_pos);
}

void VfxTrailRibbon3D::_update_process_flag() {
    if (!is_inside_tree()) {
        return;
    }
    set_process(enabled_ && auto_process_ && !coordinator_managed_);
}

void VfxTrailRibbon3D::set_enabled(bool p_enabled) {
    enabled_ = p_enabled;
    _update_process_flag();
}

void VfxTrailRibbon3D::set_emitting(bool p_emitting) { emitting_ = p_emitting; }
void VfxTrailRibbon3D::set_auto_process(bool p_auto) {
    auto_process_ = p_auto;
    _update_process_flag();
}
void VfxTrailRibbon3D::set_follow_target_path(const godot::NodePath &p_path) { follow_target_path_ = p_path; }
void VfxTrailRibbon3D::set_alignment_mode(int32_t p_mode) { alignment_mode_ = std::clamp<int32_t>(p_mode, 0, 2); }
void VfxTrailRibbon3D::set_history_steps(int32_t p_steps) {
    history_steps_ = std::clamp<int32_t>(p_steps, 2, 256);
    if (static_cast<int32_t>(history_points_.size()) > history_steps_) {
        history_points_.resize(static_cast<size_t>(history_steps_));
    }
}
void VfxTrailRibbon3D::set_head_half_width(float p_width) { head_half_width_ = std::max(0.0f, p_width); }
void VfxTrailRibbon3D::set_tail_half_width(float p_width) { tail_half_width_ = std::max(0.0f, p_width); }
void VfxTrailRibbon3D::set_min_segment_length(float p_len) { min_segment_length_ = std::max(0.001f, p_len); }
void VfxTrailRibbon3D::set_uv_tile_v(float p_tile) { uv_tile_v_ = p_tile; }

void VfxTrailRibbon3D::set_ribbon_material(const godot::Ref<godot::Material> &p_mat) {
    ribbon_material_ = p_mat;
    if (mesh_instance_id_.is_valid()) {
        if (auto *mi = godot::Object::cast_to<godot::MeshInstance3D>(godot::ObjectDB::get_instance(mesh_instance_id_))) {
            mi->set_material_override(ribbon_material_);
        }
    }
}

void VfxTrailRibbon3D::set_coordinator_managed(bool p_managed) {
    coordinator_managed_ = p_managed;
    _update_process_flag();
}

void VfxTrailRibbon3D::_ensure_mesh_instance() {
    if (!is_inside_tree()) {
        return;
    }
    auto *mi = mesh_instance_id_.is_valid()
        ? godot::Object::cast_to<godot::MeshInstance3D>(godot::ObjectDB::get_instance(mesh_instance_id_))
        : nullptr;
    if (!mi) {
        mi = godot::Object::cast_to<godot::MeshInstance3D>(get_node_or_null("VfxTrailRibbonMesh"));
        if (!mi) {
            mi = memnew(godot::MeshInstance3D);
            mi->set_name("VfxTrailRibbonMesh");
            add_child(mi);
            mi->set_owner(nullptr);
        }
        mesh_instance_id_ = godot::ObjectID(mi->get_instance_id());
    }
    if (!array_mesh_.is_valid()) {
        array_mesh_.instantiate();
    }
    mi->set_mesh(array_mesh_);
    mi->set_as_top_level(true);
    mi->set_global_transform(godot::Transform3D());
    if (ribbon_material_.is_valid()) {
        mi->set_material_override(ribbon_material_);
    }
}

void VfxTrailRibbon3D::sample_point(const godot::Vector3 &p_world_pos) {
    if (!history_points_.empty()) {
        const float dist_sq = history_points_.front().distance_squared_to(p_world_pos);
        if (dist_sq < min_segment_length_ * min_segment_length_) {
            return;
        }
    }
    history_points_.insert(history_points_.begin(), p_world_pos);
    if (static_cast<int32_t>(history_points_.size()) > history_steps_) {
        history_points_.resize(static_cast<size_t>(history_steps_));
    }
}

int32_t VfxTrailRibbon3D::rebuild_mesh(const godot::Vector3 &p_camera_origin) {
    return rebuild_mesh_with_dod(p_camera_origin, nullptr);
}

int32_t VfxTrailRibbon3D::rebuild_mesh_with_dod(const godot::Vector3 &p_camera_origin, VfxDOD *p_opt_dod) {
    if (!is_inside_tree()) {
        return 0;
    }
    _ensure_mesh_instance();
    if (!array_mesh_.is_valid()) {
        return 0;
    }
    array_mesh_->clear_surfaces();
    if (history_points_.size() < 2u) {
        emitted_vertex_count_ = 0u;
        return 0;
    }

    core::VfxRibbonConfigPOD cfg{};
    cfg.camera_origin[0]   = static_cast<float>(p_camera_origin.x);
    cfg.camera_origin[1]   = static_cast<float>(p_camera_origin.y);
    cfg.camera_origin[2]   = static_cast<float>(p_camera_origin.z);
    cfg.head_half_width    = head_half_width_;
    cfg.tail_half_width    = tail_half_width_;
    cfg.num_trails         = 1;
    cfg.history_steps      = static_cast<int32_t>(history_points_.size());
    cfg.uv_tile_v          = uv_tile_v_;
    cfg.min_segment_length = min_segment_length_;
    cfg.alignment_mode     = static_cast<uint8_t>(alignment_mode_);

    std::vector<float> flat_hist(history_points_.size() * 3u);
    for (size_t i = 0u; i < history_points_.size(); ++i) {
        flat_hist[i * 3u + 0u] = static_cast<float>(history_points_[i].x);
        flat_hist[i * 3u + 1u] = static_cast<float>(history_points_[i].y);
        flat_hist[i * 3u + 2u] = static_cast<float>(history_points_[i].z);
    }

    VfxDOD local_dod;
    VfxDOD *dod = p_opt_dod ? p_opt_dod : &local_dod;
    emitted_vertex_count_ = dod->build_trail_ribbon_scratch(cfg, flat_hist.data(), history_points_.size());
    if (emitted_vertex_count_ < 3u) {
        return 0;
    }

    const auto &verts = dod->scratch_verts_xyz3();
    const auto &uvs   = dod->scratch_uvs_xy2();

    godot::PackedVector3Array p_verts;
    godot::PackedVector2Array p_uvs;
    p_verts.resize(static_cast<int64_t>(emitted_vertex_count_));
    p_uvs.resize(static_cast<int64_t>(emitted_vertex_count_));
    for (uint32_t i = 0u; i < emitted_vertex_count_; ++i) {
        p_verts.set(static_cast<int64_t>(i), godot::Vector3(verts[i * 3u + 0u], verts[i * 3u + 1u], verts[i * 3u + 2u]));
        p_uvs.set(static_cast<int64_t>(i), godot::Vector2(uvs[i * 2u + 0u], uvs[i * 2u + 1u]));
    }

    godot::Array arrays;
    arrays.resize(godot::Mesh::ARRAY_MAX);
    arrays[godot::Mesh::ARRAY_VERTEX] = p_verts;
    arrays[godot::Mesh::ARRAY_TEX_UV] = p_uvs;
    array_mesh_->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);

    return static_cast<int32_t>(emitted_vertex_count_);
}

void VfxTrailRibbon3D::clear_trail() {
    history_points_.clear();
    emitted_vertex_count_ = 0u;
    if (array_mesh_.is_valid()) {
        array_mesh_->clear_surfaces();
    }
}

} // namespace ideam::godot_ext
