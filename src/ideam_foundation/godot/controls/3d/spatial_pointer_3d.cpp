#include "godot/controls/3d/spatial_pointer_3d.h"

#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/physics_direct_space_state3d.hpp>
#include <godot_cpp/classes/physics_ray_query_parameters3d.hpp>
#include <godot_cpp/classes/sphere_mesh.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void SpatialPointer3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_max_distance", "distance"), &SpatialPointer3D::set_max_distance);
    ClassDB::bind_method(D_METHOD("get_max_distance"), &SpatialPointer3D::get_max_distance);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "max_distance", PROPERTY_HINT_RANGE, "0.2,100.0,0.1,suffix:m"),
        "set_max_distance",
        "get_max_distance"
    );

    ClassDB::bind_method(D_METHOD("set_ui_collision_mask", "mask"), &SpatialPointer3D::set_ui_collision_mask);
    ClassDB::bind_method(D_METHOD("get_ui_collision_mask"), &SpatialPointer3D::get_ui_collision_mask);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "ui_collision_mask", PROPERTY_HINT_LAYERS_3D_PHYSICS),
        "set_ui_collision_mask",
        "get_ui_collision_mask"
    );

    ClassDB::bind_method(D_METHOD("set_pointer_enabled", "enabled"), &SpatialPointer3D::set_pointer_enabled);
    ClassDB::bind_method(D_METHOD("get_pointer_enabled"), &SpatialPointer3D::get_pointer_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "pointer_enabled"), "set_pointer_enabled", "get_pointer_enabled");

    ClassDB::bind_method(D_METHOD("set_show_laser_beam", "show"), &SpatialPointer3D::set_show_laser_beam);
    ClassDB::bind_method(D_METHOD("get_show_laser_beam"), &SpatialPointer3D::get_show_laser_beam);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "show_laser_beam"), "set_show_laser_beam", "get_show_laser_beam");

    ClassDB::bind_method(D_METHOD("set_enable_direct_poke", "enable"), &SpatialPointer3D::set_enable_direct_poke);
    ClassDB::bind_method(D_METHOD("get_enable_direct_poke"), &SpatialPointer3D::get_enable_direct_poke);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enable_direct_poke"), "set_enable_direct_poke", "get_enable_direct_poke");

    ClassDB::bind_method(D_METHOD("set_poke_radius", "radius"), &SpatialPointer3D::set_poke_radius);
    ClassDB::bind_method(D_METHOD("get_poke_radius"), &SpatialPointer3D::get_poke_radius);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "poke_radius", PROPERTY_HINT_RANGE, "0.005,0.15,0.005,suffix:m"),
        "set_poke_radius",
        "get_poke_radius"
    );

    ClassDB::bind_method(D_METHOD("press_button", "button_id"), &SpatialPointer3D::press_button, DEFVAL(1));
    ClassDB::bind_method(D_METHOD("release_button", "button_id"), &SpatialPointer3D::release_button, DEFVAL(1));
    ClassDB::bind_method(
        D_METHOD("update_from_camera_mouse", "camera", "screen_pos"),
        &SpatialPointer3D::update_from_camera_mouse
    );
    ClassDB::bind_method(D_METHOD("is_hitting_ui"), &SpatialPointer3D::is_hitting_ui);
    ClassDB::bind_method(D_METHOD("get_hovered_control"), &SpatialPointer3D::get_hovered_control);
    ClassDB::bind_method(D_METHOD("get_last_hit_point"), &SpatialPointer3D::get_last_hit_point);

    ADD_SIGNAL(MethodInfo("ui_pointer_entered", PropertyInfo(Variant::OBJECT, "control_3d", PROPERTY_HINT_NODE_TYPE, "Control3D")));
    ADD_SIGNAL(MethodInfo("ui_pointer_exited"));
}

void SpatialPointer3D::_ready() {
    _ensure_visuals();
    set_process(true);
}

void SpatialPointer3D::_ensure_visuals() {
    if (!beam_mesh_) {
        beam_mesh_ = memnew(godot::MeshInstance3D);
        beam_mesh_->set_name("LaserBeam");
        godot::Ref<godot::BoxMesh> bm;
        bm.instantiate();
        bm->set_size(godot::Vector3(0.004f, 0.004f, 1.0f));
        beam_mesh_->set_mesh(bm);

        godot::Ref<godot::StandardMaterial3D> mat;
        mat.instantiate();
        mat->set_shading_mode(godot::BaseMaterial3D::SHADING_MODE_UNSHADED);
        mat->set_albedo(godot::Color(0.28f, 0.85f, 1.0f, 0.85f));
        mat->set_transparency(godot::BaseMaterial3D::TRANSPARENCY_ALPHA);
        beam_mesh_->set_material_override(mat);
        add_child(beam_mesh_);
    }

    if (!reticle_mesh_) {
        reticle_mesh_ = memnew(godot::MeshInstance3D);
        reticle_mesh_->set_name("HitReticle");
        godot::Ref<godot::SphereMesh> sm;
        sm.instantiate();
        sm->set_radius(0.012f);
        sm->set_height(0.024f);
        reticle_mesh_->set_mesh(sm);

        godot::Ref<godot::StandardMaterial3D> mat;
        mat.instantiate();
        mat->set_shading_mode(godot::BaseMaterial3D::SHADING_MODE_UNSHADED);
        mat->set_albedo(godot::Color(1.0f, 0.95f, 0.65f, 1.0f));
        reticle_mesh_->set_material_override(mat);
        reticle_mesh_->set_visible(false);
        add_child(reticle_mesh_);
    }
}

void SpatialPointer3D::_update_visuals(const godot::Vector3 &p_origin, const godot::Vector3 &p_dir, float p_hit_dist, bool p_hit) {
    (void)p_origin;
    (void)p_dir;
    if (beam_mesh_) {
        beam_mesh_->set_visible(pointer_enabled_ && show_laser_beam_);
        const float len = p_hit ? std::max(0.02f, p_hit_dist) : max_distance_;
        beam_mesh_->set_scale(godot::Vector3(1.0f, 1.0f, len));
        beam_mesh_->set_position(godot::Vector3(0.0f, 0.0f, -len * 0.5f));
    }
    if (reticle_mesh_) {
        reticle_mesh_->set_visible(pointer_enabled_ && show_laser_beam_ && p_hit);
        if (p_hit) {
            reticle_mesh_->set_position(godot::Vector3(0.0f, 0.0f, -p_hit_dist));
        }
    }
}

Control3D *SpatialPointer3D::_raycast_control_3d(
    const godot::Vector3 &p_origin,
    const godot::Vector3 &p_dir,
    godot::Vector3 &r_hit_point
) const {
    godot::Ref<godot::World3D> world = get_world_3d();
    if (world.is_null()) {
        return nullptr;
    }
    godot::PhysicsDirectSpaceState3D *space = world->get_direct_space_state();
    if (!space) {
        return nullptr;
    }

    const float cast_len = enable_direct_poke_ ? poke_radius_ : max_distance_;
    godot::Ref<godot::PhysicsRayQueryParameters3D> query = godot::PhysicsRayQueryParameters3D::create(
        p_origin,
        p_origin + p_dir * cast_len,
        ui_collision_mask_
    );
    query->set_collide_with_areas(true);
    query->set_collide_with_bodies(false);

    const godot::Dictionary hit = space->intersect_ray(query);
    if (hit.is_empty()) {
        return nullptr;
    }

    r_hit_point = hit["position"];
    godot::Object *collider = hit["collider"];
    if (!collider) {
        return nullptr;
    }

    if (collider->has_meta("ideam_control_3d")) {
        return godot::Object::cast_to<Control3D>(collider->get_meta("ideam_control_3d"));
    }
    if (godot::Node *n = godot::Object::cast_to<godot::Node>(collider)) {
        return godot::Object::cast_to<Control3D>(n->get_parent());
    }
    return nullptr;
}

void SpatialPointer3D::_process_ray(const godot::Vector3 &p_origin, const godot::Vector3 &p_dir) {
    last_ray_origin_ = p_origin;
    godot::Vector3 hit_pt = p_origin + p_dir * max_distance_;
    Control3D *new_target = _raycast_control_3d(p_origin, p_dir, hit_pt);
    Control3D *locked = locked_control_id_.is_valid()
        ? godot::Object::cast_to<Control3D>(godot::ObjectDB::get_instance(locked_control_id_))
        : nullptr;

    if (locked) {
        new_target = locked;
    }

    Control3D *prev_target = hovered_control_id_.is_valid()
        ? godot::Object::cast_to<Control3D>(godot::ObjectDB::get_instance(hovered_control_id_))
        : nullptr;

    has_hit_ = (new_target != nullptr);
    const float hit_dist = has_hit_ ? p_origin.distance_to(hit_pt) : max_distance_;
    _update_visuals(p_origin, p_dir, hit_dist, has_hit_);

    if (new_target != prev_target) {
        if (prev_target) {
            prev_target->handle_pointer_event(POINTER_EVENT_EXITED, last_hit_point_, p_origin, active_button_id_);
            emit_signal("ui_pointer_exited");
        }
        if (new_target) {
            new_target->handle_pointer_event(POINTER_EVENT_ENTERED, hit_pt, p_origin, active_button_id_);
            emit_signal("ui_pointer_entered", new_target);
        }
        hovered_control_id_ = new_target ? godot::ObjectID(new_target->get_instance_id()) : godot::ObjectID();
    }

    if (new_target && (hit_pt.distance_squared_to(last_hit_point_) > 1e-8f || new_target != prev_target)) {
        new_target->handle_pointer_event(POINTER_EVENT_MOVED, hit_pt, p_origin, active_button_id_);
    }

    last_hit_point_ = hit_pt;
}

void SpatialPointer3D::_process(double p_delta) {
    (void)p_delta;
    if (!pointer_enabled_ || !is_inside_tree()) {
        return;
    }

    const godot::Transform3D xf = get_global_transform();
    const godot::Vector3 origin = xf.origin;
    const godot::Vector3 dir = -xf.basis.get_column(2).normalized();
    _process_ray(origin, dir);
}

void SpatialPointer3D::update_from_camera_mouse(godot::Camera3D *p_camera, const godot::Vector2 &p_screen_pos) {
    if (!pointer_enabled_ || !p_camera) {
        return;
    }
    const godot::Vector3 origin = p_camera->project_ray_origin(p_screen_pos);
    const godot::Vector3 dir = p_camera->project_ray_normal(p_screen_pos);
    _process_ray(origin, dir);
}

void SpatialPointer3D::press_button(int32_t p_button_id) {
    active_button_id_ = p_button_id;
    if (Control3D *hovered = get_hovered_control()) {
        locked_control_id_ = godot::ObjectID(hovered->get_instance_id());
        hovered->handle_pointer_event(POINTER_EVENT_PRESSED, last_hit_point_, last_ray_origin_, p_button_id);
    }
}

void SpatialPointer3D::release_button(int32_t p_button_id) {
    Control3D *target = locked_control_id_.is_valid()
        ? godot::Object::cast_to<Control3D>(godot::ObjectDB::get_instance(locked_control_id_))
        : get_hovered_control();
    locked_control_id_ = godot::ObjectID();

    if (target) {
        target->handle_pointer_event(POINTER_EVENT_RELEASED, last_hit_point_, last_ray_origin_, p_button_id);
    }
}

Control3D *SpatialPointer3D::get_hovered_control() const {
    if (hovered_control_id_.is_valid()) {
        return godot::Object::cast_to<Control3D>(godot::ObjectDB::get_instance(hovered_control_id_));
    }
    return nullptr;
}

void SpatialPointer3D::set_max_distance(float p_dist) {
    max_distance_ = std::clamp(p_dist, 0.2f, 100.0f);
}

void SpatialPointer3D::set_ui_collision_mask(uint32_t p_mask) {
    ui_collision_mask_ = p_mask;
}

void SpatialPointer3D::set_pointer_enabled(bool p_enabled) {
    pointer_enabled_ = p_enabled;
}

void SpatialPointer3D::set_show_laser_beam(bool p_show) {
    show_laser_beam_ = p_show;
}

void SpatialPointer3D::set_enable_direct_poke(bool p_enable) {
    enable_direct_poke_ = p_enable;
}

void SpatialPointer3D::set_poke_radius(float p_radius) {
    poke_radius_ = std::clamp(p_radius, 0.005f, 0.15f);
}

} // namespace ideam::godot_ext
