#include "godot/splines/spline_3d/spline_cage_node_3d.h"

#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void SplineCageNode3D::_bind_methods() {
    using namespace godot;

    ADD_GROUP("Spline Cage Volume", "");

    ClassDB::bind_method(D_METHOD("set_cage_volume", "cage_volume"), &SplineCageNode3D::set_cage_volume);
    ClassDB::bind_method(D_METHOD("get_cage_volume"), &SplineCageNode3D::get_cage_volume);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "cage_volume", PROPERTY_HINT_RESOURCE_TYPE, "SplineCageVolumeResource"),
        "set_cage_volume",
        "get_cage_volume"
    );

    ClassDB::bind_method(D_METHOD("set_u_subdivisions", "subdivs"), &SplineCageNode3D::set_u_subdivisions);
    ClassDB::bind_method(D_METHOD("get_u_subdivisions"), &SplineCageNode3D::get_u_subdivisions);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "u_subdivisions", PROPERTY_HINT_RANGE, "4,64,1"), "set_u_subdivisions", "get_u_subdivisions");

    ClassDB::bind_method(D_METHOD("set_v_subdivisions", "subdivs"), &SplineCageNode3D::set_v_subdivisions);
    ClassDB::bind_method(D_METHOD("get_v_subdivisions"), &SplineCageNode3D::get_v_subdivisions);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "v_subdivisions", PROPERTY_HINT_RANGE, "4,64,1"), "set_v_subdivisions", "get_v_subdivisions");

    ClassDB::bind_method(D_METHOD("set_gizmo_subdivisions", "subdivs"), &SplineCageNode3D::set_gizmo_subdivisions);
    ClassDB::bind_method(D_METHOD("get_gizmo_subdivisions"), &SplineCageNode3D::get_gizmo_subdivisions);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "gizmo_subdivisions", PROPERTY_HINT_RANGE, "2,32,1"), "set_gizmo_subdivisions", "get_gizmo_subdivisions");

    ClassDB::bind_method(D_METHOD("set_show_cage_handles", "show"), &SplineCageNode3D::set_show_cage_handles);
    ClassDB::bind_method(D_METHOD("get_show_cage_handles"), &SplineCageNode3D::get_show_cage_handles);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "show_cage_handles"), "set_show_cage_handles", "get_show_cage_handles");

    ClassDB::bind_method(D_METHOD("set_material_override", "material"), &SplineCageNode3D::set_material_override);
    ClassDB::bind_method(D_METHOD("get_material_override"), &SplineCageNode3D::get_material_override);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "material_override", PROPERTY_HINT_RESOURCE_TYPE, "Material"),
        "set_material_override",
        "get_material_override"
    );

    ClassDB::bind_method(D_METHOD("get_built_mesh"), &SplineCageNode3D::get_built_mesh);
    ClassDB::bind_method(D_METHOD("bake_concave_collision_shape"), &SplineCageNode3D::bake_concave_collision_shape);
    ClassDB::bind_method(D_METHOD("sample_world_frame", "u", "v"), &SplineCageNode3D::sample_world_frame);
    ClassDB::bind_method(D_METHOD("rebuild_mesh"), &SplineCageNode3D::rebuild_mesh);
    ClassDB::bind_method(D_METHOD("_on_cage_changed"), &SplineCageNode3D::_on_cage_changed);
}

SplineCageNode3D::SplineCageNode3D() {
    set_notify_transform(true);
    if (godot::RenderingServer *rs = godot::RenderingServer::get_singleton()) {
        mesh_instance_rid_ = rs->instance_create();
    }
}

SplineCageNode3D::~SplineCageNode3D() {
    const godot::Callable cb(this, "_on_cage_changed");
    if (cage_volume_.is_valid() && cage_volume_->is_connected("changed", cb)) {
        cage_volume_->disconnect("changed", cb);
    }
    if (mesh_instance_rid_.is_valid()) {
        if (godot::RenderingServer *rs = godot::RenderingServer::get_singleton()) {
            rs->free_rid(mesh_instance_rid_);
        }
        mesh_instance_rid_ = godot::RID();
    }
}

void SplineCageNode3D::_notification(int p_what) {
    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
    if (!rs) return;

    switch (p_what) {
        case NOTIFICATION_ENTER_WORLD: {
            if (mesh_instance_rid_.is_valid() && get_world_3d().is_valid()) {
                rs->instance_set_scenario(mesh_instance_rid_, get_world_3d()->get_scenario());
                rs->instance_set_transform(mesh_instance_rid_, get_global_transform());
                rs->instance_set_visible(mesh_instance_rid_, is_visible_in_tree());
            }
            rebuild_mesh();
            break;
        }
        case NOTIFICATION_EXIT_WORLD: {
            if (mesh_instance_rid_.is_valid()) {
                rs->instance_set_scenario(mesh_instance_rid_, godot::RID());
            }
            break;
        }
        case NOTIFICATION_TRANSFORM_CHANGED: {
            if (mesh_instance_rid_.is_valid()) {
                rs->instance_set_transform(mesh_instance_rid_, get_global_transform());
            }
            break;
        }
        case NOTIFICATION_VISIBILITY_CHANGED: {
            if (mesh_instance_rid_.is_valid()) {
                rs->instance_set_visible(mesh_instance_rid_, is_visible_in_tree());
            }
            break;
        }
        default:
            break;
    }
}

void SplineCageNode3D::_on_cage_changed() {
    rebuild_mesh();
    update_gizmos();
}

void SplineCageNode3D::set_cage_volume(const godot::Ref<SplineCageVolumeResource> &p_cage) {
    const godot::Callable cb(this, "_on_cage_changed");
    if (cage_volume_.is_valid() && cage_volume_->is_connected("changed", cb)) {
        cage_volume_->disconnect("changed", cb);
    }
    cage_volume_ = p_cage;
    if (cage_volume_.is_valid() && !cage_volume_->is_connected("changed", cb)) {
        cage_volume_->connect("changed", cb);
    }
    rebuild_mesh();
    update_gizmos();
}

void SplineCageNode3D::set_u_subdivisions(int p_subdivs) {
    u_subdivisions_ = std::clamp(p_subdivs, 4, 64);
    rebuild_mesh();
}

void SplineCageNode3D::set_v_subdivisions(int p_subdivs) {
    v_subdivisions_ = std::clamp(p_subdivs, 4, 64);
    rebuild_mesh();
}

void SplineCageNode3D::set_gizmo_subdivisions(int p_subdivs) {
    gizmo_subdivisions_ = std::clamp(p_subdivs, 2, 32);
    update_gizmos();
}

void SplineCageNode3D::set_show_cage_handles(bool p_show) {
    show_cage_handles_ = p_show;
    update_gizmos();
}

void SplineCageNode3D::set_material_override(const godot::Ref<godot::Material> &p_material) {
    material_override_ = p_material;
    if (mesh_instance_rid_.is_valid()) {
        if (godot::RenderingServer *rs = godot::RenderingServer::get_singleton()) {
            rs->instance_geometry_set_material_override(
                mesh_instance_rid_,
                material_override_.is_valid() ? material_override_->get_rid() : godot::RID()
            );
        }
    }
}

void SplineCageNode3D::rebuild_mesh() {
    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
    if (cage_volume_.is_null()) {
        built_mesh_.unref();
        if (rs && mesh_instance_rid_.is_valid()) {
            rs->instance_set_base(mesh_instance_rid_, godot::RID());
        }
        return;
    }

    built_mesh_ = cage_volume_->build_array_mesh(u_subdivisions_, v_subdivisions_);
    if (rs && mesh_instance_rid_.is_valid()) {
        rs->instance_set_base(
            mesh_instance_rid_,
            built_mesh_.is_valid() ? built_mesh_->get_rid() : godot::RID()
        );
        if (material_override_.is_valid()) {
            rs->instance_geometry_set_material_override(mesh_instance_rid_, material_override_->get_rid());
        }
    }
}

godot::Ref<godot::ConcavePolygonShape3D> SplineCageNode3D::bake_concave_collision_shape() const {
    if (built_mesh_.is_null()) {
        return godot::Ref<godot::ConcavePolygonShape3D>();
    }
    return built_mesh_->create_trimesh_shape();
}

godot::Transform3D SplineCageNode3D::sample_world_frame(real_t p_u, real_t p_v) const {
    if (cage_volume_.is_null()) {
        return get_global_transform();
    }
    return get_global_transform() * cage_volume_->sample_frame(p_u, p_v);
}

} // namespace ideam::godot_ext
