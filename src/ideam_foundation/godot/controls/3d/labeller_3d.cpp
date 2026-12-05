#include "godot/controls/3d/labeller_3d.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>

#include <algorithm>
#include <cstddef>

namespace ideam::godot_ext {

void Labeller3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_control_pool", "pool"), &Labeller3D::set_control_pool);
    ClassDB::bind_method(D_METHOD("get_control_pool"), &Labeller3D::get_control_pool);

    ClassDB::bind_method(D_METHOD("set_max_labels", "max_labels"), &Labeller3D::set_max_labels);
    ClassDB::bind_method(D_METHOD("get_max_labels"), &Labeller3D::get_max_labels);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_labels", PROPERTY_HINT_RANGE, "0,128,1"), "set_max_labels", "get_max_labels");

    ClassDB::bind_method(D_METHOD("set_label_distance", "distance"), &Labeller3D::set_label_distance);
    ClassDB::bind_method(D_METHOD("get_label_distance"), &Labeller3D::get_label_distance);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "label_distance", PROPERTY_HINT_RANGE, "0.0,10.0,0.05"), "set_label_distance", "get_label_distance");

    ClassDB::bind_method(
        D_METHOD("set_use_label_distance_as_percentage", "use_pct"),
        &Labeller3D::set_use_label_distance_as_percentage
    );
    ClassDB::bind_method(
        D_METHOD("get_use_label_distance_as_percentage"),
        &Labeller3D::get_use_label_distance_as_percentage
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::BOOL, "use_label_distance_as_percentage"),
        "set_use_label_distance_as_percentage",
        "get_use_label_distance_as_percentage"
    );

    ClassDB::bind_method(
        D_METHOD("set_default_position_from_target", "from_target"),
        &Labeller3D::set_default_position_from_target
    );
    ClassDB::bind_method(
        D_METHOD("get_default_position_from_target"),
        &Labeller3D::get_default_position_from_target
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::BOOL, "default_position_from_target"),
        "set_default_position_from_target",
        "get_default_position_from_target"
    );

    ClassDB::bind_method(D_METHOD("set_prelabel_time", "seconds"), &Labeller3D::set_prelabel_time);
    ClassDB::bind_method(D_METHOD("get_prelabel_time"), &Labeller3D::get_prelabel_time);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "prelabel_time", PROPERTY_HINT_RANGE, "0.0,3.0,0.01,suffix:s"),
        "set_prelabel_time",
        "get_prelabel_time"
    );

    ClassDB::bind_method(D_METHOD("set_default_priority", "priority"), &Labeller3D::set_default_priority);
    ClassDB::bind_method(D_METHOD("get_default_priority"), &Labeller3D::get_default_priority);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "default_priority"), "set_default_priority", "get_default_priority");

    ClassDB::bind_method(
        D_METHOD("target_enter", "target", "on_show", "priority", "delay"),
        &Labeller3D::target_enter,
        DEFVAL(Callable()),
        DEFVAL(0),
        DEFVAL(-1.0f)
    );
    ClassDB::bind_method(D_METHOD("target_exit", "target"), &Labeller3D::target_exit);
    ClassDB::bind_method(D_METHOD("clear_all_targets"), &Labeller3D::clear_all_targets);
}

Control3DPool *Labeller3D::_resolve_pool() const {
    if (control_pool_id_.is_valid()) {
        return godot::Object::cast_to<Control3DPool>(godot::ObjectDB::get_instance(control_pool_id_));
    }
    return nullptr;
}

void Labeller3D::set_control_pool(Control3DPool *p_pool) {
    control_pool_id_ = p_pool ? godot::ObjectID(p_pool->get_instance_id()) : godot::ObjectID();
}

void Labeller3D::set_max_labels(int32_t p_max) {
    max_labels_ = std::max<int32_t>(0, p_max);
}

void Labeller3D::set_label_distance(float p_dist) {
    label_distance_ = std::max(0.0f, p_dist);
}

void Labeller3D::set_use_label_distance_as_percentage(bool p_use_pct) {
    use_label_distance_as_percentage_ = p_use_pct;
}

void Labeller3D::set_default_position_from_target(bool p_from_target) {
    default_position_from_target_ = p_from_target;
}

void Labeller3D::set_prelabel_time(float p_time) {
    prelabel_time_ = std::max(0.0f, p_time);
}

void Labeller3D::set_default_priority(int32_t p_priority) {
    default_priority_ = p_priority;
}

void Labeller3D::_show_entry(LabelEntry &r_entry) {
    if (r_entry.shown) {
        return;
    }
    Control3DPool *pool = _resolve_pool();
    if (!pool) {
        return;
    }

    if (max_labels_ > 0 && pool->get_active_count() >= max_labels_) {
        size_t lowest_idx = entries_.size();
        int32_t lowest_prio = r_entry.priority;
        for (size_t i = 0; i < entries_.size(); ++i) {
            if (entries_[i].shown && entries_[i].priority < lowest_prio) {
                lowest_prio = entries_[i].priority;
                lowest_idx = i;
            }
        }
        if (lowest_idx == entries_.size()) {
            return;
        }
        _hide_entry(entries_[lowest_idx]);
    }

    Control3D *label = pool->request_control();
    if (!label) {
        return;
    }

    r_entry.label_control_id = godot::ObjectID(label->get_instance_id());
    r_entry.shown = true;

    if (r_entry.on_show_callback.is_valid()) {
        godot::Node3D *target = r_entry.target_id.is_valid()
            ? godot::Object::cast_to<godot::Node3D>(godot::ObjectDB::get_instance(r_entry.target_id))
            : nullptr;
        r_entry.on_show_callback.call(label, target);
    }
}

void Labeller3D::_hide_entry(LabelEntry &r_entry) {
    if (!r_entry.shown) {
        return;
    }
    if (Control3DPool *pool = _resolve_pool()) {
        if (r_entry.label_control_id.is_valid()) {
            if (Control3D *label = godot::Object::cast_to<Control3D>(godot::ObjectDB::get_instance(r_entry.label_control_id))) {
                pool->return_control(label);
            }
        }
    }
    r_entry.label_control_id = godot::ObjectID();
    r_entry.shown = false;
}

void Labeller3D::target_enter(
    godot::Node3D *p_target,
    const godot::Callable &p_on_show,
    int32_t p_priority,
    float p_delay
) {
    if (!p_target) {
        return;
    }
    const godot::ObjectID id(p_target->get_instance_id());
    for (const auto &e : entries_) {
        if (e.target_id == id) {
            return;
        }
    }

    LabelEntry entry;
    entry.target_id = id;
    entry.on_show_callback = p_on_show;
    entry.priority = p_priority;
    entry.delay_remaining = (p_delay >= 0.0f) ? p_delay : prelabel_time_;
    entry.position_from_target = default_position_from_target_;
    entries_.push_back(entry);
    set_process(true);
}

void Labeller3D::target_exit(godot::Node3D *p_target) {
    if (!p_target) {
        return;
    }
    const godot::ObjectID id(p_target->get_instance_id());
    for (size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].target_id == id) {
            _hide_entry(entries_[i]);
            entries_.erase(entries_.begin() + static_cast<ptrdiff_t>(i));
            return;
        }
    }
}

void Labeller3D::clear_all_targets() {
    for (auto &e : entries_) {
        _hide_entry(e);
    }
    entries_.clear();
}

void Labeller3D::_process(double p_delta) {
    if (entries_.empty() || !is_inside_tree()) {
        return;
    }

    const godot::Vector3 viewer_pos = get_global_position();

    for (size_t i = 0; i < entries_.size();) {
        godot::Node3D *target = entries_[i].target_id.is_valid()
            ? godot::Object::cast_to<godot::Node3D>(godot::ObjectDB::get_instance(entries_[i].target_id))
            : nullptr;
        if (!target || !target->is_inside_tree()) {
            _hide_entry(entries_[i]);
            entries_.erase(entries_.begin() + static_cast<ptrdiff_t>(i));
            continue;
        }

        if (!entries_[i].shown) {
            entries_[i].delay_remaining -= static_cast<float>(p_delta);
            if (entries_[i].delay_remaining <= 0.0f) {
                _show_entry(entries_[i]);
            }
        }

        if (entries_[i].shown && entries_[i].label_control_id.is_valid()) {
            if (Control3D *label = godot::Object::cast_to<Control3D>(godot::ObjectDB::get_instance(entries_[i].label_control_id))) {
                const godot::Vector3 target_pos = target->get_global_position();
                godot::Vector3 dir = target_pos - viewer_pos;
                const float len = dir.length();
                if (len > 1e-4f) {
                    if (!use_label_distance_as_percentage_) {
                        dir /= len;
                    }
                    dir *= label_distance_;
                    const godot::Vector3 label_pos = entries_[i].position_from_target
                        ? (target_pos - dir)
                        : (viewer_pos + dir);
                    label->set_global_position(label_pos);
                    label->look_at(label_pos + (label_pos - viewer_pos), godot::Vector3(0.0f, 1.0f, 0.0f));
                }
            }
        }
        ++i;
    }
}

} // namespace ideam::godot_ext
