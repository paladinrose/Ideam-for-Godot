#include "godot/audio/audio_occluder_mesh_3d.h"

#include "core/mesh/surface_common.h"
#include "godot/audio/data_oriented_audio.h"
#include "godot/mesh/surface_quad_mesh_provider.h"

#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/transform3d.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void AudioOccluderMesh3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &AudioOccluderMesh3D::set_enabled);
    ClassDB::bind_method(D_METHOD("is_enabled"), &AudioOccluderMesh3D::is_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");

    ClassDB::bind_method(D_METHOD("set_mesh", "mesh"), &AudioOccluderMesh3D::set_mesh);
    ClassDB::bind_method(D_METHOD("get_mesh"), &AudioOccluderMesh3D::get_mesh);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "mesh", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"), "set_mesh", "get_mesh");

    ClassDB::bind_method(D_METHOD("set_surface_provider", "provider"), &AudioOccluderMesh3D::set_surface_provider);
    ClassDB::bind_method(D_METHOD("get_surface_provider"), &AudioOccluderMesh3D::get_surface_provider);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "surface_provider", PROPERTY_HINT_RESOURCE_TYPE, "Resource"), "set_surface_provider", "get_surface_provider");

    ClassDB::bind_method(D_METHOD("set_mesh_instance_path", "path"), &AudioOccluderMesh3D::set_mesh_instance_path);
    ClassDB::bind_method(D_METHOD("get_mesh_instance_path"), &AudioOccluderMesh3D::get_mesh_instance_path);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "mesh_instance_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "MeshInstance3D"),
        "set_mesh_instance_path",
        "get_mesh_instance_path"
    );

    ClassDB::bind_method(D_METHOD("set_transmission_per_hit", "transmission"), &AudioOccluderMesh3D::set_transmission_per_hit);
    ClassDB::bind_method(D_METHOD("get_transmission_per_hit"), &AudioOccluderMesh3D::get_transmission_per_hit);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "transmission_per_hit", PROPERTY_HINT_RANGE, "0.05,1.0,0.01"),
        "set_transmission_per_hit",
        "get_transmission_per_hit"
    );

    ClassDB::bind_method(D_METHOD("set_surface_lod", "lod"), &AudioOccluderMesh3D::set_surface_lod);
    ClassDB::bind_method(D_METHOD("get_surface_lod"), &AudioOccluderMesh3D::get_surface_lod);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "surface_lod", PROPERTY_HINT_RANGE, "0,3,1"),
        "set_surface_lod",
        "get_surface_lod"
    );

    ClassDB::bind_method(D_METHOD("rebuild_occluder_geometry"), &AudioOccluderMesh3D::rebuild_occluder_geometry);
    ClassDB::bind_method(D_METHOD("get_triangle_count"), &AudioOccluderMesh3D::get_triangle_count);
}

void AudioOccluderMesh3D::_enter_tree() {
    if (DataOrientedAudio *coord = DataOrientedAudio::get_active_coordinator()) {
        coord->register_occluder_mesh(this);
    }
    _sync_to_coordinator();
}

void AudioOccluderMesh3D::_exit_tree() {
    if (DataOrientedAudio *coord = DataOrientedAudio::get_active_coordinator()) {
        coord->unregister_occluder_mesh(this);
    }
}

void AudioOccluderMesh3D::_ready() {
    (void)rebuild_occluder_geometry();
}

void AudioOccluderMesh3D::set_enabled(bool p_enabled) {
    enabled_ = p_enabled;
    _sync_to_coordinator();
}

void AudioOccluderMesh3D::set_mesh(const godot::Ref<godot::Mesh> &p_mesh) {
    mesh_ = p_mesh;
    if (is_inside_tree()) {
        (void)rebuild_occluder_geometry();
    }
}

void AudioOccluderMesh3D::set_surface_provider(const godot::Ref<godot::Resource> &p_provider) {
    surface_provider_ = p_provider;
    if (is_inside_tree()) {
        (void)rebuild_occluder_geometry();
    }
}

void AudioOccluderMesh3D::set_mesh_instance_path(const godot::NodePath &p_path) {
    mesh_instance_path_ = p_path;
    if (is_inside_tree()) {
        (void)rebuild_occluder_geometry();
    }
}

void AudioOccluderMesh3D::set_transmission_per_hit(float p_tx) {
    transmission_per_hit_ = std::clamp(p_tx, 0.05f, 1.0f);
    _sync_to_coordinator();
}

void AudioOccluderMesh3D::set_surface_lod(int32_t p_lod) {
    surface_lod_ = std::clamp<int32_t>(p_lod, 0, 3);
    if (is_inside_tree() && surface_provider_.is_valid()) {
        (void)rebuild_occluder_geometry();
    }
}

void AudioOccluderMesh3D::_sync_to_coordinator() {
    DataOrientedAudio *coord = DataOrientedAudio::get_active_coordinator();
    if (!coord) {
        return;
    }
    if (!enabled_ || cached_world_verts_xyz3_.size() < 9u) {
        coord->dod_mut().remove_occluder_mesh(static_cast<uint64_t>(get_instance_id()));
        return;
    }
    coord->dod_mut().upsert_occluder_mesh(
        static_cast<uint64_t>(get_instance_id()),
        cached_world_verts_xyz3_,
        cached_indices_u32_,
        transmission_per_hit_
    );
}

int32_t AudioOccluderMesh3D::rebuild_occluder_geometry() {
    cached_world_verts_xyz3_.clear();
    cached_indices_u32_.clear();

    const godot::Transform3D xf = is_inside_tree() ? get_global_transform() : get_transform();

    // 1. Optional Tier 1 IdeamMesh ISurfaceQuadMeshProvider extraction
    if (surface_provider_.is_valid()) {
        if (const auto *provider = dynamic_cast<const ISurfaceQuadMeshProvider *>(surface_provider_.ptr())) {
            if (provider->has_surface_quad_mesh()) {
                const core::SurfaceQuadMesh3D<real_t> qm = provider->build_surface_quad_mesh(static_cast<uint32_t>(surface_lod_));
                cached_world_verts_xyz3_.reserve(qm.positions.size() * 3u);
                for (const auto &p : qm.positions) {
                    const godot::Vector3 wp = xf.xform(godot::Vector3(
                        static_cast<real_t>(p.x),
                        static_cast<real_t>(p.y),
                        static_cast<real_t>(p.z)
                    ));
                    cached_world_verts_xyz3_.push_back(static_cast<float>(wp.x));
                    cached_world_verts_xyz3_.push_back(static_cast<float>(wp.y));
                    cached_world_verts_xyz3_.push_back(static_cast<float>(wp.z));
                }
                cached_indices_u32_.reserve(qm.quads.size() * 6u);
                for (const core::SurfaceQuadFacePod &q : qm.quads) {
                    cached_indices_u32_.push_back(q[0]);
                    cached_indices_u32_.push_back(q[1]);
                    cached_indices_u32_.push_back(q[2]);
                    cached_indices_u32_.push_back(q[0]);
                    cached_indices_u32_.push_back(q[2]);
                    cached_indices_u32_.push_back(q[3]);
                }
                _sync_to_coordinator();
                return get_triangle_count();
            }
        }
    }

    // 2. Fallback to Mesh / MeshInstance3D extraction
    godot::Ref<godot::Mesh> src_mesh = mesh_;
    godot::Transform3D mesh_xf = xf;
    if (src_mesh.is_null() && !mesh_instance_path_.is_empty() && is_inside_tree()) {
        if (auto *mi = godot::Object::cast_to<godot::MeshInstance3D>(get_node_or_null(mesh_instance_path_))) {
            src_mesh = mi->get_mesh();
            mesh_xf  = mi->get_global_transform();
        }
    }

    if (src_mesh.is_valid()) {
        const int32_t surf_count = src_mesh->get_surface_count();
        for (int32_t s = 0; s < surf_count; ++s) {
            const godot::Array arrays = src_mesh->surface_get_arrays(s);
            if (arrays.size() <= godot::Mesh::ARRAY_VERTEX) {
                continue;
            }
            const godot::PackedVector3Array verts = arrays[godot::Mesh::ARRAY_VERTEX];
            if (verts.is_empty()) {
                continue;
            }
            const uint32_t base_v = static_cast<uint32_t>(cached_world_verts_xyz3_.size() / 3u);
            for (int64_t vi = 0; vi < verts.size(); ++vi) {
                const godot::Vector3 wp = mesh_xf.xform(verts[vi]);
                cached_world_verts_xyz3_.push_back(static_cast<float>(wp.x));
                cached_world_verts_xyz3_.push_back(static_cast<float>(wp.y));
                cached_world_verts_xyz3_.push_back(static_cast<float>(wp.z));
            }
            if (arrays.size() > godot::Mesh::ARRAY_INDEX &&
                arrays[godot::Mesh::ARRAY_INDEX].get_type() == godot::Variant::PACKED_INT32_ARRAY) {
                const godot::PackedInt32Array idx = arrays[godot::Mesh::ARRAY_INDEX];
                for (int64_t ii = 0; ii < idx.size(); ++ii) {
                    cached_indices_u32_.push_back(base_v + static_cast<uint32_t>(idx[ii]));
                }
            } else {
                for (int64_t vi = 0; vi < verts.size(); ++vi) {
                    cached_indices_u32_.push_back(base_v + static_cast<uint32_t>(vi));
                }
            }
        }
    }

    _sync_to_coordinator();
    return get_triangle_count();
}

int32_t AudioOccluderMesh3D::get_triangle_count() const noexcept {
    if (!cached_indices_u32_.empty()) {
        return static_cast<int32_t>(cached_indices_u32_.size() / 3u);
    }
    return static_cast<int32_t>(cached_world_verts_xyz3_.size() / 9u);
}

} // namespace ideam::godot_ext
