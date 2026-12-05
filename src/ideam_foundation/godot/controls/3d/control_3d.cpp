#include "godot/controls/3d/control_3d.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/box_shape3d.hpp>
#include <godot_cpp/classes/quad_mesh.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

void Control3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_atlas_viewport", "atlas"), &Control3D::set_atlas_viewport);
    ClassDB::bind_method(D_METHOD("get_atlas_viewport"), &Control3D::get_atlas_viewport);

    ClassDB::bind_method(D_METHOD("set_bound_control", "control"), &Control3D::set_bound_control);
    ClassDB::bind_method(D_METHOD("get_bound_control"), &Control3D::get_bound_control);

    ClassDB::bind_method(D_METHOD("set_restore_control_on_release", "restore"), &Control3D::set_restore_control_on_release);
    ClassDB::bind_method(D_METHOD("get_restore_control_on_release"), &Control3D::get_restore_control_on_release);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "restore_control_on_release"), "set_restore_control_on_release", "get_restore_control_on_release");

    ClassDB::bind_method(D_METHOD("set_theme_3d", "theme"), &Control3D::set_theme_3d);
    ClassDB::bind_method(D_METHOD("get_theme_3d"), &Control3D::get_theme_3d);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "theme_3d", PROPERTY_HINT_RESOURCE_TYPE, "Control3DTheme"), "set_theme_3d", "get_theme_3d");

    ClassDB::bind_method(D_METHOD("set_panel_size", "size"), &Control3D::set_panel_size);
    ClassDB::bind_method(D_METHOD("get_panel_size"), &Control3D::get_panel_size);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "panel_size"), "set_panel_size", "get_panel_size");

    ClassDB::bind_method(D_METHOD("set_curvature_radians", "radians"), &Control3D::set_curvature_radians);
    ClassDB::bind_method(D_METHOD("get_curvature_radians"), &Control3D::get_curvature_radians);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "curvature_radians", PROPERTY_HINT_RANGE, "0.0,3.14,0.05,suffix:rad"),
        "set_curvature_radians",
        "get_curvature_radians"
    );

    ClassDB::bind_method(D_METHOD("set_ui_collision_layer", "layer"), &Control3D::set_ui_collision_layer);
    ClassDB::bind_method(D_METHOD("get_ui_collision_layer"), &Control3D::get_ui_collision_layer);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "ui_collision_layer", PROPERTY_HINT_LAYERS_3D_PHYSICS),
        "set_ui_collision_layer",
        "get_ui_collision_layer"
    );

    ClassDB::bind_method(D_METHOD("sync_atlas_uv_uniform"), &Control3D::sync_atlas_uv_uniform);
    ClassDB::bind_method(
        D_METHOD("handle_pointer_event", "event_type", "world_hit", "world_origin", "button_index"),
        &Control3D::handle_pointer_event,
        DEFVAL(1)
    );
    ClassDB::bind_method(D_METHOD("_on_atlas_repacked"), &Control3D::_on_atlas_repacked);
    ClassDB::bind_method(D_METHOD("_on_theme_changed"), &Control3D::_on_theme_changed);

    ADD_SIGNAL(MethodInfo("pointer_entered"));
    ADD_SIGNAL(MethodInfo("pointer_exited"));
    ADD_SIGNAL(MethodInfo("pointer_pressed", PropertyInfo(Variant::INT, "button_index")));
    ADD_SIGNAL(MethodInfo("pointer_released", PropertyInfo(Variant::INT, "button_index")));
    ADD_SIGNAL(MethodInfo("pointer_moved", PropertyInfo(Variant::VECTOR2, "local_uv")));
}

Control3D::~Control3D() {
    if (UIAtlasSubViewport *atlas = _resolve_atlas()) {
        if (godot::Control *ctrl = _resolve_control()) {
            atlas->unregister_control(ctrl);
        }
    }
    if (theme_3d_.is_valid() && theme_3d_->is_connected("changed", godot::Callable(this, "_on_theme_changed"))) {
        theme_3d_->disconnect("changed", godot::Callable(this, "_on_theme_changed"));
    }
}

void Control3D::_ready() {
    _ensure_internal_nodes();
    _rebuild_panel_mesh_and_collider();
    _apply_theme_3d();
    sync_atlas_uv_uniform();
    set_process(true);
}

void Control3D::_ensure_internal_nodes() {
    if (!mesh_instance_) {
        mesh_instance_ = memnew(godot::MeshInstance3D);
        mesh_instance_->set_name("Control3DMesh");
        add_child(mesh_instance_);
    }
    if (!hit_area_) {
        hit_area_ = memnew(godot::Area3D);
        hit_area_->set_name("Control3DHitArea");
        hit_area_->set_collision_layer(collision_layer_);
        hit_area_->set_collision_mask(0);
        hit_area_->set_meta("ideam_control_3d", this);
        add_child(hit_area_);
    }
    if (!hit_shape_) {
        hit_shape_ = memnew(godot::CollisionShape3D);
        hit_shape_->set_name("Control3DHitShape");
        hit_area_->add_child(hit_shape_);
    }
}

void Control3D::_rebuild_panel_mesh_and_collider() {
    if (!mesh_instance_ || !hit_shape_) {
        return;
    }

    if (theme_3d_.is_valid() && theme_3d_->get_panel_mesh().is_valid()) {
        mesh_instance_->set_mesh(theme_3d_->get_panel_mesh());
    } else if (curvature_radians_ > 0.01f) {
        const int32_t segs = std::clamp(curve_segments_, 4, 64);
        const float arc_len = std::max(0.05f, panel_size_.x);
        const float half_h = std::max(0.05f, panel_size_.y) * 0.5f;
        const float radius = arc_len / curvature_radians_;

        godot::PackedVector3Array verts;
        godot::PackedVector3Array norms;
        godot::PackedVector2Array uvs;
        godot::PackedInt32Array indices;

        verts.resize((segs + 1) * 2);
        norms.resize((segs + 1) * 2);
        uvs.resize((segs + 1) * 2);

        for (int32_t i = 0; i <= segs; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(segs);
            const float theta = (u - 0.5f) * curvature_radians_;
            const float x = std::sin(theta) * radius;
            const float z = radius - std::cos(theta) * radius;
            const godot::Vector3 n(-std::sin(theta), 0.0f, std::cos(theta));

            verts.set(i * 2 + 0, godot::Vector3(x, half_h, z));
            verts.set(i * 2 + 1, godot::Vector3(x, -half_h, z));
            norms.set(i * 2 + 0, n);
            norms.set(i * 2 + 1, n);
            uvs.set(i * 2 + 0, godot::Vector2(u, 0.0f));
            uvs.set(i * 2 + 1, godot::Vector2(u, 1.0f));

            if (i < segs) {
                const int32_t b = i * 2;
                indices.push_back(b + 0);
                indices.push_back(b + 2);
                indices.push_back(b + 1);
                indices.push_back(b + 1);
                indices.push_back(b + 2);
                indices.push_back(b + 3);
            }
        }

        godot::Array arrays;
        arrays.resize(godot::Mesh::ARRAY_MAX);
        arrays[godot::Mesh::ARRAY_VERTEX] = verts;
        arrays[godot::Mesh::ARRAY_NORMAL] = norms;
        arrays[godot::Mesh::ARRAY_TEX_UV] = uvs;
        arrays[godot::Mesh::ARRAY_INDEX] = indices;

        godot::Ref<godot::ArrayMesh> curved;
        curved.instantiate();
        curved->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
        mesh_instance_->set_mesh(curved);
    } else {
        godot::Ref<godot::QuadMesh> quad;
        quad.instantiate();
        quad->set_size(panel_size_);
        mesh_instance_->set_mesh(quad);
    }

    godot::Ref<godot::BoxShape3D> box;
    box.instantiate();
    const float depth = (curvature_radians_ > 0.01f)
        ? std::max(0.04f, (panel_size_.x / curvature_radians_) * (1.0f - std::cos(curvature_radians_ * 0.5f)) + 0.03f)
        : 0.02f;
    box->set_size(godot::Vector3(std::max(0.05f, panel_size_.x), std::max(0.05f, panel_size_.y), depth));
    hit_shape_->set_shape(box);
    hit_shape_->set_position(godot::Vector3(0.0f, 0.0f, (curvature_radians_ > 0.01f) ? (depth * 0.5f) : 0.0f));
}

void Control3D::_apply_theme_3d() {
    if (!mesh_instance_) {
        return;
    }

    if (theme_3d_.is_valid() && theme_3d_->get_override_material().is_valid()) {
        mesh_instance_->set_material_override(theme_3d_->get_override_material());
    } else if (UIAtlasSubViewport *atlas = _resolve_atlas()) {
        mesh_instance_->set_material_override(atlas->get_shared_atlas_material());
    }

    if (theme_3d_.is_valid() && theme_3d_->get_ui_theme().is_valid()) {
        if (godot::Control *ctrl = _resolve_control()) {
            ctrl->set_theme(theme_3d_->get_ui_theme());
            if (UIAtlasSubViewport *atlas = _resolve_atlas()) {
                atlas->mark_dirty();
            }
        }
    }
}

void Control3D::_on_atlas_repacked() {
    sync_atlas_uv_uniform();
}

void Control3D::_on_theme_changed() {
    _rebuild_panel_mesh_and_collider();
    _apply_theme_3d();
    sync_atlas_uv_uniform();
}

UIAtlasSubViewport *Control3D::_resolve_atlas() const {
    if (atlas_viewport_id_.is_valid()) {
        return godot::Object::cast_to<UIAtlasSubViewport>(godot::ObjectDB::get_instance(atlas_viewport_id_));
    }
    return nullptr;
}

godot::Control *Control3D::_resolve_control() const {
    if (bound_control_id_.is_valid()) {
        return godot::Object::cast_to<godot::Control>(godot::ObjectDB::get_instance(bound_control_id_));
    }
    return nullptr;
}

godot::Vector2 Control3D::_world_hit_to_local_uv(const godot::Vector3 &p_world_hit) const {
    const godot::Vector3 local = to_local(p_world_hit);
    const float w = std::max(0.001f, panel_size_.x);
    const float h = std::max(0.001f, panel_size_.y);

    float u = 0.5f;
    if (curvature_radians_ > 0.01f) {
        const float radius = w / curvature_radians_;
        const float theta = std::atan2(local.x, radius - local.z);
        u = (theta / curvature_radians_) + 0.5f;
    } else {
        u = (local.x / w) + 0.5f;
    }
    const float v = 0.5f - (local.y / h);
    return godot::Vector2(std::clamp(u, 0.0f, 1.0f), std::clamp(v, 0.0f, 1.0f));
}

void Control3D::set_atlas_viewport(UIAtlasSubViewport *p_atlas) {
    if (UIAtlasSubViewport *old_atlas = _resolve_atlas()) {
        if (old_atlas->is_connected("atlas_repacked", godot::Callable(this, "_on_atlas_repacked"))) {
            old_atlas->disconnect("atlas_repacked", godot::Callable(this, "_on_atlas_repacked"));
        }
        if (godot::Control *ctrl = _resolve_control()) {
            old_atlas->unregister_control(ctrl);
        }
    }

    atlas_viewport_id_ = p_atlas ? godot::ObjectID(p_atlas->get_instance_id()) : godot::ObjectID();

    if (p_atlas) {
        if (!p_atlas->is_connected("atlas_repacked", godot::Callable(this, "_on_atlas_repacked"))) {
            p_atlas->connect("atlas_repacked", godot::Callable(this, "_on_atlas_repacked"));
        }
        if (godot::Control *ctrl = _resolve_control()) {
            p_atlas->register_control(ctrl, restore_control_on_release_);
        }
    }

    _apply_theme_3d();
    sync_atlas_uv_uniform();
}

void Control3D::set_bound_control(godot::Control *p_control) {
    if (UIAtlasSubViewport *atlas = _resolve_atlas()) {
        if (godot::Control *old_ctrl = _resolve_control()) {
            atlas->unregister_control(old_ctrl);
        }
    }

    bound_control_id_ = p_control ? godot::ObjectID(p_control->get_instance_id()) : godot::ObjectID();

    if (p_control) {
        if (UIAtlasSubViewport *atlas = _resolve_atlas()) {
            atlas->register_control(p_control, restore_control_on_release_);
        }
    }

    _apply_theme_3d();
    sync_atlas_uv_uniform();
}

void Control3D::set_restore_control_on_release(bool p_restore) {
    restore_control_on_release_ = p_restore;
}

void Control3D::set_theme_3d(const godot::Ref<Control3DTheme> &p_theme) {
    if (theme_3d_.is_valid() && theme_3d_->is_connected("changed", godot::Callable(this, "_on_theme_changed"))) {
        theme_3d_->disconnect("changed", godot::Callable(this, "_on_theme_changed"));
    }
    theme_3d_ = p_theme;
    if (theme_3d_.is_valid()) {
        theme_3d_->connect("changed", godot::Callable(this, "_on_theme_changed"));
    }
    _on_theme_changed();
}

void Control3D::set_panel_size(const godot::Vector2 &p_size) {
    panel_size_ = godot::Vector2(std::max(0.05f, p_size.x), std::max(0.05f, p_size.y));
    _rebuild_panel_mesh_and_collider();
}

void Control3D::set_curvature_radians(float p_radians) {
    curvature_radians_ = std::clamp(p_radians, 0.0f, 3.14159f);
    _rebuild_panel_mesh_and_collider();
}

void Control3D::set_ui_collision_layer(uint32_t p_layer) {
    collision_layer_ = p_layer;
    if (hit_area_) {
        hit_area_->set_collision_layer(collision_layer_);
    }
}

void Control3D::sync_atlas_uv_uniform() {
    if (!mesh_instance_) {
        return;
    }
    UIAtlasSubViewport *atlas = _resolve_atlas();
    godot::Control *ctrl = _resolve_control();
    if (!atlas || !ctrl) {
        return;
    }

    const godot::Vector4 uv_rect = atlas->get_control_uv_rect(ctrl);
    mesh_instance_->set_instance_shader_parameter("atlas_uv_rect", uv_rect);
}

void Control3D::handle_pointer_event(
    SpatialPointerEventType p_event_type,
    const godot::Vector3 &p_world_hit,
    const godot::Vector3 &p_world_origin,
    int32_t p_button_index
) {
    (void)p_world_origin;
    const godot::Vector2 uv = _world_hit_to_local_uv(p_world_hit);
    const godot::Vector2 prev_uv = last_local_uv_;
    last_local_uv_ = uv;

    if (p_event_type == POINTER_EVENT_ENTERED) {
        is_hovered_ = true;
        emit_signal("pointer_entered");
    } else if (p_event_type == POINTER_EVENT_EXITED) {
        is_hovered_ = false;
        is_pressed_ = false;
        emit_signal("pointer_exited");
    } else if (p_event_type == POINTER_EVENT_PRESSED) {
        is_pressed_ = true;
        emit_signal("pointer_pressed", p_button_index);
    } else if (p_event_type == POINTER_EVENT_RELEASED) {
        is_pressed_ = false;
        emit_signal("pointer_released", p_button_index);
    } else if (p_event_type == POINTER_EVENT_MOVED) {
        emit_signal("pointer_moved", uv);
    }

    if (mesh_instance_) {
        mesh_instance_->set_instance_shader_parameter("hover_boost", is_pressed_ ? 1.0f : (is_hovered_ ? 0.5f : 0.0f));
        if (theme_3d_.is_valid()) {
            const godot::Color tint = is_pressed_ ? theme_3d_->get_pressed_tint()
                                    : (is_hovered_ ? theme_3d_->get_hover_tint() : theme_3d_->get_idle_tint());
            mesh_instance_->set_instance_shader_parameter("panel_tint", godot::Vector4(tint.r, tint.g, tint.b, tint.a));
        }
    }

    if (UIAtlasSubViewport *atlas = _resolve_atlas()) {
        if (godot::Control *ctrl = _resolve_control()) {
            atlas->dispatch_pointer_event(ctrl, p_event_type, uv, prev_uv, p_button_index);
        }
    }
}

void Control3D::_process(double p_delta) {
    if (!mesh_instance_ || theme_3d_.is_null()) {
        return;
    }

    const godot::Ref<godot::Mesh> mesh = mesh_instance_->get_mesh();
    if (mesh.is_null()) {
        return;
    }

    const godot::Dictionary targets = is_pressed_ ? theme_3d_->get_pressed_blend_shapes()
                                    : (is_hovered_ ? theme_3d_->get_hover_blend_shapes() : godot::Dictionary());
    const float alpha = std::clamp(static_cast<float>(p_delta) * theme_3d_->get_blend_transition_speed(), 0.0f, 1.0f);

    const int32_t bs_count = mesh_instance_->get_blend_shape_count();
    for (int32_t i = 0; i < bs_count; ++i) {
        const godot::String bs_name = mesh->_get_blend_shape_name(i);
        const float goal = targets.has(bs_name) ? static_cast<float>(targets[bs_name]) : 0.0f;
        const float cur = mesh_instance_->get_blend_shape_value(i);
        if (std::abs(goal - cur) > 1e-4f) {
            mesh_instance_->set_blend_shape_value(i, cur + (goal - cur) * alpha);
        }
    }
}

} // namespace ideam::godot_ext
