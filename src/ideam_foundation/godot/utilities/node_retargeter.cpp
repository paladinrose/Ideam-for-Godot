#include "godot/utilities/node_retargeter.h"

#include "godot/utilities/node_lookup_helpers.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void NodeRetargeter::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("set_source_targets", "targets"), &NodeRetargeter::set_source_targets);
    godot::ClassDB::bind_method(godot::D_METHOD("get_source_targets"), &NodeRetargeter::get_source_targets);
    ADD_PROPERTY(
            godot::PropertyInfo(godot::Variant::ARRAY, "source_targets", godot::PROPERTY_HINT_ARRAY_TYPE, "String"),
            "set_source_targets",
            "get_source_targets");

    godot::ClassDB::bind_method(godot::D_METHOD("set_destinations", "destinations"), &NodeRetargeter::set_destinations);
    godot::ClassDB::bind_method(godot::D_METHOD("get_destinations"), &NodeRetargeter::get_destinations);
    ADD_PROPERTY(
            godot::PropertyInfo(godot::Variant::ARRAY, "destinations", godot::PROPERTY_HINT_ARRAY_TYPE, "String"),
            "set_destinations",
            "get_destinations");

    godot::ClassDB::bind_method(
            godot::D_METHOD("set_destination_retarget_properties", "properties"),
            &NodeRetargeter::set_destination_retarget_properties);
    godot::ClassDB::bind_method(
            godot::D_METHOD("get_destination_retarget_properties"),
            &NodeRetargeter::get_destination_retarget_properties);
    ADD_PROPERTY(
            godot::PropertyInfo(
                    godot::Variant::ARRAY,
                    "destination_retarget_properties",
                    godot::PROPERTY_HINT_ARRAY_TYPE,
                    "String"),
            "set_destination_retarget_properties",
            "get_destination_retarget_properties");

    godot::ClassDB::bind_method(
            godot::D_METHOD("add_retarget", "source", "destination", "destination_property"),
            &NodeRetargeter::add_retarget);
    godot::ClassDB::bind_method(godot::D_METHOD("remove_retarget_at", "id"), &NodeRetargeter::remove_retarget_at);
    godot::ClassDB::bind_method(
            godot::D_METHOD("retarget", "source_root", "destination_root"),
            &NodeRetargeter::retarget);
    godot::ClassDB::bind_method(
            godot::D_METHOD("clear_set_targets", "source_root", "destination_root"),
            &NodeRetargeter::clear_set_targets);
}

void NodeRetargeter::set_source_targets(const godot::TypedArray<godot::String> &p_targets) {
    source_targets_ = p_targets;
}

godot::TypedArray<godot::String> NodeRetargeter::get_source_targets() const {
    return source_targets_;
}

void NodeRetargeter::set_destinations(const godot::TypedArray<godot::String> &p_destinations) {
    destinations_ = p_destinations;
}

godot::TypedArray<godot::String> NodeRetargeter::get_destinations() const {
    return destinations_;
}

void NodeRetargeter::set_destination_retarget_properties(const godot::TypedArray<godot::String> &p_properties) {
    destination_retarget_properties_ = p_properties;
}

godot::TypedArray<godot::String> NodeRetargeter::get_destination_retarget_properties() const {
    return destination_retarget_properties_;
}

void NodeRetargeter::add_retarget(
        const godot::String &p_source,
        const godot::String &p_destination,
        const godot::String &p_destination_property) {
    source_targets_.append(p_source);
    destinations_.append(p_destination);
    destination_retarget_properties_.append(p_destination_property);
}

void NodeRetargeter::remove_retarget_at(int p_id) {
    if (p_id < 0) {
        return;
    }
    if (p_id < source_targets_.size()) {
        source_targets_.remove_at(p_id);
    }
    if (p_id < destinations_.size()) {
        destinations_.remove_at(p_id);
    }
    if (p_id < destination_retarget_properties_.size()) {
        destination_retarget_properties_.remove_at(p_id);
    }
}

void NodeRetargeter::retarget(godot::Node *p_source_root, godot::Node *p_destination_root) {
    if (!p_source_root || !p_destination_root) {
        return;
    }

    const int64_t count = std::min({
            source_targets_.size(),
            destinations_.size(),
            destination_retarget_properties_.size(),
    });

    for (int64_t i = 0; i < count; ++i) {
        godot::Node *source = detail::resolve_relative_node(p_source_root, source_targets_[i]);
        if (!source) {
            continue;
        }
        godot::Node *destination = detail::resolve_relative_node(p_destination_root, destinations_[i]);
        if (!destination) {
            continue;
        }
        const godot::StringName prop_name = destination_retarget_properties_[i];
        if (detail::object_has_property(destination, prop_name)) {
            destination->set(prop_name, source);
        }
    }
}

void NodeRetargeter::clear_set_targets(godot::Node *p_source_root, godot::Node *p_destination_root) {
    if (!p_source_root || !p_destination_root) {
        return;
    }

    const int64_t count = std::min({
            source_targets_.size(),
            destinations_.size(),
            destination_retarget_properties_.size(),
    });

    for (int64_t i = 0; i < count; ++i) {
        godot::Node *source = detail::resolve_relative_node(p_source_root, source_targets_[i]);
        if (!source) {
            continue;
        }
        godot::Node *destination = detail::resolve_relative_node(p_destination_root, destinations_[i]);
        if (!destination) {
            continue;
        }
        const godot::StringName prop_name = destination_retarget_properties_[i];
        if (!detail::object_has_property(destination, prop_name)) {
            continue;
        }
        const godot::Variant current_val = destination->get(prop_name);
        if (current_val.get_type() == godot::Variant::OBJECT &&
                godot::Object::cast_to<godot::Node>(current_val) == source) {
            destination->set(prop_name, nullptr);
        }
    }
}

} // namespace ideam::godot_ext
