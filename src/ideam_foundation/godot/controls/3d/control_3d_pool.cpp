#include "godot/controls/3d/control_3d_pool.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void Control3DPool::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_atlas_viewport", "atlas"), &Control3DPool::set_atlas_viewport);
    ClassDB::bind_method(D_METHOD("get_atlas_viewport"), &Control3DPool::get_atlas_viewport);

    ClassDB::bind_method(D_METHOD("set_default_theme", "theme"), &Control3DPool::set_default_theme);
    ClassDB::bind_method(D_METHOD("get_default_theme"), &Control3DPool::get_default_theme);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "default_theme", PROPERTY_HINT_RESOURCE_TYPE, "Control3DTheme"),
        "set_default_theme",
        "get_default_theme"
    );

    ClassDB::bind_method(D_METHOD("set_default_panel_size", "size"), &Control3DPool::set_default_panel_size);
    ClassDB::bind_method(D_METHOD("get_default_panel_size"), &Control3DPool::get_default_panel_size);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "default_panel_size"), "set_default_panel_size", "get_default_panel_size");

    ClassDB::bind_method(D_METHOD("set_max_pool_size", "max_size"), &Control3DPool::set_max_pool_size);
    ClassDB::bind_method(D_METHOD("get_max_pool_size"), &Control3DPool::get_max_pool_size);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "max_pool_size", PROPERTY_HINT_RANGE, "0,256,1"),
        "set_max_pool_size",
        "get_max_pool_size"
    );

    ClassDB::bind_method(D_METHOD("request_control"), &Control3DPool::request_control);
    ClassDB::bind_method(D_METHOD("return_control", "control"), &Control3DPool::return_control);
    ClassDB::bind_method(D_METHOD("get_active_count"), &Control3DPool::get_active_count);

    ADD_SIGNAL(MethodInfo("control_sent", PropertyInfo(Variant::OBJECT, "control", PROPERTY_HINT_NODE_TYPE, "Control3D")));
    ADD_SIGNAL(MethodInfo("control_returned", PropertyInfo(Variant::OBJECT, "control", PROPERTY_HINT_NODE_TYPE, "Control3D")));
}

void Control3DPool::set_atlas_viewport(UIAtlasSubViewport *p_atlas) {
    atlas_viewport_id_ = p_atlas ? godot::ObjectID(p_atlas->get_instance_id()) : godot::ObjectID();
}

UIAtlasSubViewport *Control3DPool::get_atlas_viewport() const {
    if (atlas_viewport_id_.is_valid()) {
        return godot::Object::cast_to<UIAtlasSubViewport>(godot::ObjectDB::get_instance(atlas_viewport_id_));
    }
    return nullptr;
}

void Control3DPool::set_default_theme(const godot::Ref<Control3DTheme> &p_theme) {
    default_theme_ = p_theme;
}

void Control3DPool::set_default_panel_size(const godot::Vector2 &p_size) {
    default_panel_size_ = p_size;
}

void Control3DPool::set_max_pool_size(int32_t p_max) {
    max_pool_size_ = std::max<int32_t>(0, p_max);
}

Control3D *Control3DPool::_create_pooled_control() {
    auto *c3d = memnew(Control3D);
    c3d->set_name(godot::String("PooledControl3D_") + godot::String::num_int64(static_cast<int64_t>(slots_.size())));
    c3d->set_panel_size(default_panel_size_);
    if (default_theme_.is_valid()) {
        c3d->set_theme_3d(default_theme_);
    }
    add_child(c3d);
    if (UIAtlasSubViewport *atlas = get_atlas_viewport()) {
        c3d->set_atlas_viewport(atlas);
    }
    slots_.push_back(PoolSlot{ godot::ObjectID(c3d->get_instance_id()), false });
    return c3d;
}

Control3D *Control3DPool::request_control() {
    for (auto &slot : slots_) {
        if (!slot.available || !slot.control_3d_id.is_valid()) {
            continue;
        }
        if (Control3D *c3d = godot::Object::cast_to<Control3D>(godot::ObjectDB::get_instance(slot.control_3d_id))) {
            slot.available = false;
            c3d->set_visible(true);
            c3d->sync_atlas_uv_uniform();
            emit_signal("control_sent", c3d);
            return c3d;
        }
    }

    if (max_pool_size_ <= 0 || static_cast<int32_t>(slots_.size()) < max_pool_size_) {
        Control3D *created = _create_pooled_control();
        emit_signal("control_sent", created);
        return created;
    }

    return nullptr;
}

void Control3DPool::return_control(Control3D *p_control) {
    if (!p_control) {
        return;
    }
    const godot::ObjectID id(p_control->get_instance_id());
    for (auto &slot : slots_) {
        if (slot.control_3d_id == id) {
            slot.available = true;
            p_control->set_visible(false);
            emit_signal("control_returned", p_control);
            return;
        }
    }
}

int32_t Control3DPool::get_active_count() const {
    int32_t active = 0;
    for (const auto &slot : slots_) {
        if (!slot.available) {
            ++active;
        }
    }
    return active;
}

} // namespace ideam::godot_ext
