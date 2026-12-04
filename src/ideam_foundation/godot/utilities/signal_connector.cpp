#include "godot/utilities/signal_connector.h"

#include "godot/utilities/node_lookup_helpers.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void SignalConnector::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("set_source_targets", "targets"), &SignalConnector::set_source_targets);
    godot::ClassDB::bind_method(godot::D_METHOD("get_source_targets"), &SignalConnector::get_source_targets);
    ADD_PROPERTY(
            godot::PropertyInfo(godot::Variant::ARRAY, "source_targets", godot::PROPERTY_HINT_ARRAY_TYPE, "String"),
            "set_source_targets",
            "get_source_targets");

    godot::ClassDB::bind_method(
            godot::D_METHOD("set_source_target_functions", "functions"),
            &SignalConnector::set_source_target_functions);
    godot::ClassDB::bind_method(
            godot::D_METHOD("get_source_target_functions"),
            &SignalConnector::get_source_target_functions);
    ADD_PROPERTY(
            godot::PropertyInfo(
                    godot::Variant::ARRAY,
                    "source_target_functions",
                    godot::PROPERTY_HINT_ARRAY_TYPE,
                    "String"),
            "set_source_target_functions",
            "get_source_target_functions");

    godot::ClassDB::bind_method(godot::D_METHOD("set_destinations", "destinations"), &SignalConnector::set_destinations);
    godot::ClassDB::bind_method(godot::D_METHOD("get_destinations"), &SignalConnector::get_destinations);
    ADD_PROPERTY(
            godot::PropertyInfo(godot::Variant::ARRAY, "destinations", godot::PROPERTY_HINT_ARRAY_TYPE, "String"),
            "set_destinations",
            "get_destinations");

    godot::ClassDB::bind_method(
            godot::D_METHOD("set_destination_signals", "signals"),
            &SignalConnector::set_destination_signals);
    godot::ClassDB::bind_method(
            godot::D_METHOD("get_destination_signals"),
            &SignalConnector::get_destination_signals);
    ADD_PROPERTY(
            godot::PropertyInfo(
                    godot::Variant::ARRAY,
                    "destination_signals",
                    godot::PROPERTY_HINT_ARRAY_TYPE,
                    "String"),
            "set_destination_signals",
            "get_destination_signals");

    godot::ClassDB::bind_method(
            godot::D_METHOD("add_signal_connection", "source", "source_function", "destination", "destination_signal"),
            &SignalConnector::add_signal_connection);
    godot::ClassDB::bind_method(
            godot::D_METHOD("remove_signal_connection_at", "id"),
            &SignalConnector::remove_signal_connection_at);
    godot::ClassDB::bind_method(
            godot::D_METHOD("connect_signals", "source_root", "destination_root"),
            &SignalConnector::connect_signals);
    godot::ClassDB::bind_method(
            godot::D_METHOD("disconnect_signals", "source_root", "destination_root"),
            &SignalConnector::disconnect_signals);
}

void SignalConnector::set_source_targets(const godot::TypedArray<godot::String> &p_targets) {
    source_targets_ = p_targets;
}

godot::TypedArray<godot::String> SignalConnector::get_source_targets() const {
    return source_targets_;
}

void SignalConnector::set_source_target_functions(const godot::TypedArray<godot::String> &p_functions) {
    source_target_functions_ = p_functions;
}

godot::TypedArray<godot::String> SignalConnector::get_source_target_functions() const {
    return source_target_functions_;
}

void SignalConnector::set_destinations(const godot::TypedArray<godot::String> &p_destinations) {
    destinations_ = p_destinations;
}

godot::TypedArray<godot::String> SignalConnector::get_destinations() const {
    return destinations_;
}

void SignalConnector::set_destination_signals(const godot::TypedArray<godot::String> &p_signals) {
    destination_signals_ = p_signals;
}

godot::TypedArray<godot::String> SignalConnector::get_destination_signals() const {
    return destination_signals_;
}

void SignalConnector::add_signal_connection(
        const godot::String &p_source,
        const godot::String &p_source_function,
        const godot::String &p_destination,
        const godot::String &p_destination_signal) {
    source_targets_.append(p_source);
    source_target_functions_.append(p_source_function);
    destinations_.append(p_destination);
    destination_signals_.append(p_destination_signal);
}

void SignalConnector::remove_signal_connection_at(int p_id) {
    if (p_id < 0) {
        return;
    }
    if (p_id < source_targets_.size()) {
        source_targets_.remove_at(p_id);
    }
    if (p_id < source_target_functions_.size()) {
        source_target_functions_.remove_at(p_id);
    }
    if (p_id < destinations_.size()) {
        destinations_.remove_at(p_id);
    }
    if (p_id < destination_signals_.size()) {
        destination_signals_.remove_at(p_id);
    }
}

void SignalConnector::connect_signals(godot::Node *p_source_root, godot::Node *p_destination_root) {
    if (!p_source_root || !p_destination_root) {
        return;
    }

    const int64_t count = std::min({
            source_targets_.size(),
            source_target_functions_.size(),
            destinations_.size(),
            destination_signals_.size(),
    });

    for (int64_t i = 0; i < count; ++i) {
        godot::Node *source = detail::resolve_relative_node(p_source_root, source_targets_[i]);
        if (!source) {
            continue;
        }
        const godot::StringName method_name = source_target_functions_[i];
        if (!source->has_method(method_name)) {
            continue;
        }
        godot::Node *destination = detail::resolve_relative_node(p_destination_root, destinations_[i]);
        if (!destination) {
            continue;
        }
        const godot::StringName dest_signal = destination_signals_[i];
        if (!destination->has_signal(dest_signal)) {
            continue;
        }

        const godot::Callable source_callable(source, method_name);
        if (!destination->is_connected(dest_signal, source_callable)) {
            destination->connect(dest_signal, source_callable);
        }
    }
}

void SignalConnector::disconnect_signals(godot::Node *p_source_root, godot::Node *p_destination_root) {
    if (!p_source_root || !p_destination_root) {
        return;
    }

    const int64_t count = std::min({
            source_targets_.size(),
            source_target_functions_.size(),
            destinations_.size(),
            destination_signals_.size(),
    });

    for (int64_t i = 0; i < count; ++i) {
        godot::Node *source = detail::resolve_relative_node(p_source_root, source_targets_[i]);
        if (!source) {
            continue;
        }
        const godot::StringName method_name = source_target_functions_[i];
        if (!source->has_method(method_name)) {
            continue;
        }
        godot::Node *destination = detail::resolve_relative_node(p_destination_root, destinations_[i]);
        if (!destination) {
            continue;
        }
        const godot::StringName dest_signal = destination_signals_[i];
        if (!destination->has_signal(dest_signal)) {
            continue;
        }

        const godot::Callable source_callable(source, method_name);
        if (destination->is_connected(dest_signal, source_callable)) {
            destination->disconnect(dest_signal, source_callable);
        }
    }
}

} // namespace ideam::godot_ext
