#include "godot/world_streaming/streaming_target.h"

#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void StreamingTarget::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_target_node_path", "path"), &StreamingTarget::set_target_node_path);
    ClassDB::bind_method(D_METHOD("get_target_node_path"), &StreamingTarget::get_target_node_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "target_node_path"), "set_target_node_path", "get_target_node_path");

    ClassDB::bind_method(D_METHOD("set_target_property_path", "property_path"), &StreamingTarget::set_target_property_path);
    ClassDB::bind_method(D_METHOD("get_target_property_path"), &StreamingTarget::get_target_property_path);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "target_property_path"), "set_target_property_path", "get_target_property_path");

    ClassDB::bind_method(D_METHOD("set_load_radius", "radius"), &StreamingTarget::set_load_radius);
    ClassDB::bind_method(D_METHOD("get_load_radius"), &StreamingTarget::get_load_radius);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "load_radius", PROPERTY_HINT_RANGE, "0.0,4096.0,0.5"), "set_load_radius", "get_load_radius");

    ClassDB::bind_method(D_METHOD("set_weight", "weight"), &StreamingTarget::set_weight);
    ClassDB::bind_method(D_METHOD("get_weight"), &StreamingTarget::get_weight);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "weight", PROPERTY_HINT_RANGE, "0.01,100.0,0.05"), "set_weight", "get_weight");

    ClassDB::bind_method(D_METHOD("set_graph_node_id", "node_id"), &StreamingTarget::set_graph_node_id);
    ClassDB::bind_method(D_METHOD("get_graph_node_id"), &StreamingTarget::get_graph_node_id);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "graph_node_id"), "set_graph_node_id", "get_graph_node_id");

    ClassDB::bind_method(D_METHOD("set_scalar_value", "value"), &StreamingTarget::set_scalar_value);
    ClassDB::bind_method(D_METHOD("get_scalar_value"), &StreamingTarget::get_scalar_value);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "scalar_value"), "set_scalar_value", "get_scalar_value");

    ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &StreamingTarget::set_enabled);
    ClassDB::bind_method(D_METHOD("get_enabled"), &StreamingTarget::get_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "get_enabled");
}

void StreamingTarget::set_load_radius(float p_radius) {
    load_radius_ = std::max(0.0f, p_radius);
}

void StreamingTarget::set_weight(float p_weight) {
    weight_ = std::max(0.001f, p_weight);
}

core::StreamingTargetPOD StreamingTarget::build_target_pod(uint32_t p_target_id, float p_dt) {
    core::StreamingTargetPOD tgt{};
    if (!enabled_) {
        tgt.target_id = core::INVALID_ID;
        tgt.weight = 0.0f;
        return tgt;
    }

    godot::Node *source = nullptr;
    if (!target_node_path_.is_empty() && is_inside_tree()) {
        source = get_node_or_null(target_node_path_);
    }
    if (!source) {
        source = get_parent();
    }

    godot::Vector4 sampled(scalar_value_, 0.0f, 0.0f, load_radius_);
    int64_t sampled_graph_id = graph_node_id_;

    if (source && !target_property_path_.is_empty()) {
        const godot::Variant v = source->get_indexed(godot::NodePath(target_property_path_));
        switch (v.get_type()) {
            case godot::Variant::FLOAT:
                sampled.x = static_cast<float>(static_cast<double>(v));
                break;
            case godot::Variant::INT:
                sampled.x = static_cast<float>(static_cast<int64_t>(v));
                sampled_graph_id = static_cast<int64_t>(v);
                break;
            case godot::Variant::VECTOR2: {
                const godot::Vector2 p = v;
                sampled.x = p.x;
                sampled.z = p.y;
                break;
            }
            case godot::Variant::VECTOR3: {
                const godot::Vector3 p = v;
                sampled.x = p.x;
                sampled.y = p.y;
                sampled.z = p.z;
                break;
            }
            case godot::Variant::VECTOR4: {
                const godot::Vector4 p = v;
                sampled.x = p.x;
                sampled.y = p.y;
                sampled.z = p.z;
                break;
            }
            default:
                break;
        }
    } else if (auto *n3d = godot::Object::cast_to<godot::Node3D>(source)) {
        const godot::Vector3 p = n3d->get_global_position();
        sampled.x = p.x;
        sampled.y = p.y;
        sampled.z = p.z;
    } else if (auto *n2d = godot::Object::cast_to<godot::Node2D>(source)) {
        const godot::Vector2 p = n2d->get_global_position();
        sampled.x = p.x;
        sampled.z = p.y;
    }

    godot::Vector4 vel(0.0f, 0.0f, 0.0f, 0.0f);
    if (has_prev_value_ && p_dt > 1.0e-5f) {
        vel = (sampled - prev_value_) / p_dt;
        vel.w = 0.0f;
    }
    prev_value_ = sampled;
    has_prev_value_ = true;

    tgt.value[0] = sampled.x;
    tgt.value[1] = sampled.y;
    tgt.value[2] = sampled.z;
    tgt.value[3] = load_radius_;
    tgt.velocity[0] = vel.x;
    tgt.velocity[1] = vel.y;
    tgt.velocity[2] = vel.z;
    tgt.velocity[3] = 0.0f;
    tgt.graph_node_id = static_cast<uint64_t>(std::max<int64_t>(0, sampled_graph_id));
    tgt.weight = weight_;
    tgt.target_id = p_target_id;
    return tgt;
}

} // namespace ideam::godot_ext
