#include "godot/primitives/constraint_matrix_resource.h"

#include "core/primitives/constraint_matrix_core.h"
#include "core/utilities/seed_stream.h"

#include <algorithm>

namespace ideam::godot_ext {

namespace {

bool _array_contains_string(const godot::PackedStringArray &p_arr, const godot::String &p_target) {
    for (int64_t i = 0; i < p_arr.size(); ++i) {
        if (p_arr[i] == p_target) {
            return true;
        }
    }
    return false;
}

} // namespace

void ConstraintMatrixResource::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_matrix_name", "name"), &ConstraintMatrixResource::set_matrix_name);
    ClassDB::bind_method(D_METHOD("get_matrix_name"), &ConstraintMatrixResource::get_matrix_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "matrix_name"), "set_matrix_name", "get_matrix_name");

    ClassDB::bind_method(D_METHOD("set_axes", "axes"), &ConstraintMatrixResource::set_axes);
    ClassDB::bind_method(D_METHOD("get_axes"), &ConstraintMatrixResource::get_axes);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "axes"), "set_axes", "get_axes");

    ClassDB::bind_method(D_METHOD("set_cells", "cells"), &ConstraintMatrixResource::set_cells);
    ClassDB::bind_method(D_METHOD("get_cells"), &ConstraintMatrixResource::get_cells);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "cells"), "set_cells", "get_cells");

    ClassDB::bind_method(D_METHOD("define_axis", "axis_name", "values"), &ConstraintMatrixResource::define_axis);
    ClassDB::bind_method(D_METHOD("remove_axis", "axis_name"), &ConstraintMatrixResource::remove_axis);
    ClassDB::bind_method(D_METHOD("get_axis_count"), &ConstraintMatrixResource::get_axis_count);
    ClassDB::bind_method(D_METHOD("get_axis_names"), &ConstraintMatrixResource::get_axis_names);
    ClassDB::bind_method(D_METHOD("get_axis_values", "axis_name"), &ConstraintMatrixResource::get_axis_values);

    ClassDB::bind_method(D_METHOD("make_cell_key", "coordinates"), &ConstraintMatrixResource::make_cell_key);
    ClassDB::bind_method(
            D_METHOD("set_cell_tag_gates", "coordinates", "required_tags", "admitted_tags", "rejected_tags", "strict_admitted"),
            &ConstraintMatrixResource::set_cell_tag_gates,
            DEFVAL(false));
    ClassDB::bind_method(
            D_METHOD("set_cell_parameter_envelope", "coordinates", "param_name", "min_value", "default_value", "max_value"),
            &ConstraintMatrixResource::set_cell_parameter_envelope);

    ClassDB::bind_method(D_METHOD("has_cell", "coordinates"), &ConstraintMatrixResource::has_cell);
    ClassDB::bind_method(D_METHOD("get_cell_data", "coordinates"), &ConstraintMatrixResource::get_cell_data);
    ClassDB::bind_method(D_METHOD("evaluate_tags", "coordinates", "candidate_tags"), &ConstraintMatrixResource::evaluate_tags);

    ClassDB::bind_method(D_METHOD("has_parameter_envelope", "coordinates", "param_name"), &ConstraintMatrixResource::has_parameter_envelope);
    ClassDB::bind_method(D_METHOD("get_parameter_envelope", "coordinates", "param_name"), &ConstraintMatrixResource::get_parameter_envelope);
    ClassDB::bind_method(D_METHOD("clamp_parameter", "coordinates", "param_name", "value"), &ConstraintMatrixResource::clamp_parameter);
    ClassDB::bind_method(D_METHOD("sample_parameter", "coordinates", "param_name", "seed"), &ConstraintMatrixResource::sample_parameter);

    ClassDB::bind_method(D_METHOD("clear_matrix"), &ConstraintMatrixResource::clear_matrix);
}

void ConstraintMatrixResource::set_matrix_name(const godot::String &p_name) {
    matrix_name_ = p_name;
    emit_changed();
}

void ConstraintMatrixResource::set_axes(const godot::Array &p_axes) {
    axes_ = p_axes;
    emit_changed();
}

void ConstraintMatrixResource::set_cells(const godot::Dictionary &p_cells) {
    cells_ = p_cells;
    emit_changed();
}

void ConstraintMatrixResource::define_axis(const godot::StringName &p_axis_name, const godot::PackedStringArray &p_values) {
    godot::Dictionary axis;
    axis["name"] = p_axis_name;
    axis["values"] = p_values;

    for (int i = 0; i < axes_.size(); ++i) {
        if (axes_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = axes_[i];
        if (godot::StringName(existing.get("name", godot::StringName())) == p_axis_name) {
            axes_[i] = axis;
            emit_changed();
            return;
        }
    }
    axes_.push_back(axis);
    emit_changed();
}

bool ConstraintMatrixResource::remove_axis(const godot::StringName &p_axis_name) {
    for (int i = 0; i < axes_.size(); ++i) {
        if (axes_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = axes_[i];
        if (godot::StringName(existing.get("name", godot::StringName())) == p_axis_name) {
            axes_.remove_at(i);
            emit_changed();
            return true;
        }
    }
    return false;
}

int ConstraintMatrixResource::get_axis_count() const {
    return static_cast<int>(axes_.size());
}

godot::PackedStringArray ConstraintMatrixResource::get_axis_names() const {
    godot::PackedStringArray out;
    out.resize(axes_.size());
    for (int i = 0; i < axes_.size(); ++i) {
        if (axes_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = axes_[i];
            out.set(i, godot::String(d.get("name", "")));
        }
    }
    return out;
}

godot::PackedStringArray ConstraintMatrixResource::get_axis_values(const godot::StringName &p_axis_name) const {
    for (int i = 0; i < axes_.size(); ++i) {
        if (axes_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary d = axes_[i];
        if (godot::StringName(d.get("name", godot::StringName())) == p_axis_name) {
            return godot::PackedStringArray(d.get("values", godot::PackedStringArray()));
        }
    }
    return godot::PackedStringArray();
}

godot::String ConstraintMatrixResource::make_cell_key(const godot::PackedStringArray &p_coordinates) const {
    godot::String key;
    for (int64_t i = 0; i < p_coordinates.size(); ++i) {
        if (i > 0) {
            key += "|";
        }
        key += p_coordinates[i];
    }
    return key;
}

void ConstraintMatrixResource::set_cell_tag_gates(
        const godot::PackedStringArray &p_coordinates,
        const godot::PackedStringArray &p_required_tags,
        const godot::PackedStringArray &p_admitted_tags,
        const godot::PackedStringArray &p_rejected_tags,
        bool p_strict_admitted) {
    const godot::String key = make_cell_key(p_coordinates);
    godot::Dictionary cell = cells_.has(key) ? godot::Dictionary(cells_[key]) : godot::Dictionary();
    cell["required_tags"] = p_required_tags;
    cell["admitted_tags"] = p_admitted_tags;
    cell["rejected_tags"] = p_rejected_tags;
    cell["strict_admitted"] = p_strict_admitted;
    if (!cell.has("envelopes")) {
        cell["envelopes"] = godot::Dictionary();
    }
    cells_[key] = cell;
    emit_changed();
}

void ConstraintMatrixResource::set_cell_parameter_envelope(
        const godot::PackedStringArray &p_coordinates,
        const godot::StringName &p_param_name,
        float p_min_value,
        float p_default_value,
        float p_max_value) {
    const float lo = std::min(p_min_value, p_max_value);
    const float hi = std::max(p_min_value, p_max_value);
    const float def_val = std::clamp(p_default_value, lo, hi);

    const godot::String key = make_cell_key(p_coordinates);
    godot::Dictionary cell = cells_.has(key) ? godot::Dictionary(cells_[key]) : godot::Dictionary();
    if (!cell.has("required_tags")) {
        cell["required_tags"] = godot::PackedStringArray();
    }
    if (!cell.has("admitted_tags")) {
        cell["admitted_tags"] = godot::PackedStringArray();
    }
    if (!cell.has("rejected_tags")) {
        cell["rejected_tags"] = godot::PackedStringArray();
    }
    if (!cell.has("strict_admitted")) {
        cell["strict_admitted"] = false;
    }

    godot::Dictionary envelopes = cell.has("envelopes") ? godot::Dictionary(cell["envelopes"]) : godot::Dictionary();
    envelopes[godot::String(p_param_name)] = godot::Vector3(lo, def_val, hi);
    cell["envelopes"] = envelopes;
    cells_[key] = cell;
    emit_changed();
}

bool ConstraintMatrixResource::has_cell(const godot::PackedStringArray &p_coordinates) const {
    return cells_.has(make_cell_key(p_coordinates));
}

godot::Dictionary ConstraintMatrixResource::get_cell_data(const godot::PackedStringArray &p_coordinates) const {
    const godot::String key = make_cell_key(p_coordinates);
    if (!cells_.has(key)) {
        return godot::Dictionary();
    }
    const godot::Dictionary d = cells_[key];
    return d.duplicate(true);
}

bool ConstraintMatrixResource::evaluate_tags(
        const godot::PackedStringArray &p_coordinates,
        const godot::PackedStringArray &p_candidate_tags) const {
    const godot::String key = make_cell_key(p_coordinates);
    if (!cells_.has(key)) {
        return true; // Undefined cell = unconstrained.
    }

    const godot::Dictionary cell = cells_[key];
    const godot::PackedStringArray required = cell.get("required_tags", godot::PackedStringArray());
    const godot::PackedStringArray admitted = cell.get("admitted_tags", godot::PackedStringArray());
    const godot::PackedStringArray rejected = cell.get("rejected_tags", godot::PackedStringArray());
    const bool strict_admitted = static_cast<bool>(cell.get("strict_admitted", false));

    // 1. Reject gate: any rejected tag disqualifies the candidate.
    for (int64_t i = 0; i < p_candidate_tags.size(); ++i) {
        if (_array_contains_string(rejected, p_candidate_tags[i])) {
            return false;
        }
    }

    // 2. Require gate: every required tag must be present.
    for (int64_t i = 0; i < required.size(); ++i) {
        if (!_array_contains_string(p_candidate_tags, required[i])) {
            return false;
        }
    }

    // 3. Admit gate (if non-empty).
    if (admitted.size() > 0) {
        if (strict_admitted) {
            for (int64_t i = 0; i < p_candidate_tags.size(); ++i) {
                if (!_array_contains_string(admitted, p_candidate_tags[i])) {
                    return false;
                }
            }
        } else if (p_candidate_tags.size() > 0) {
            bool any_match = false;
            for (int64_t i = 0; i < p_candidate_tags.size(); ++i) {
                if (_array_contains_string(admitted, p_candidate_tags[i])) {
                    any_match = true;
                    break;
                }
            }
            if (!any_match) {
                return false;
            }
        }
    }

    return true;
}

bool ConstraintMatrixResource::has_parameter_envelope(
        const godot::PackedStringArray &p_coordinates,
        const godot::StringName &p_param_name) const {
    const godot::String key = make_cell_key(p_coordinates);
    if (!cells_.has(key)) {
        return false;
    }
    const godot::Dictionary cell = cells_[key];
    if (!cell.has("envelopes")) {
        return false;
    }
    const godot::Dictionary envelopes = cell["envelopes"];
    return envelopes.has(godot::String(p_param_name));
}

godot::Vector3 ConstraintMatrixResource::get_parameter_envelope(
        const godot::PackedStringArray &p_coordinates,
        const godot::StringName &p_param_name) const {
    const godot::String key = make_cell_key(p_coordinates);
    if (!cells_.has(key)) {
        return godot::Vector3(0.0f, 0.0f, 1.0f);
    }
    const godot::Dictionary cell = cells_[key];
    if (!cell.has("envelopes")) {
        return godot::Vector3(0.0f, 0.0f, 1.0f);
    }
    const godot::Dictionary envelopes = cell["envelopes"];
    const godot::String param_key = godot::String(p_param_name);
    if (!envelopes.has(param_key)) {
        return godot::Vector3(0.0f, 0.0f, 1.0f);
    }
    return godot::Vector3(envelopes[param_key]);
}

float ConstraintMatrixResource::clamp_parameter(
        const godot::PackedStringArray &p_coordinates,
        const godot::StringName &p_param_name,
        float p_value) const {
    if (!has_parameter_envelope(p_coordinates, p_param_name)) {
        return p_value;
    }
    const godot::Vector3 env_vec = get_parameter_envelope(p_coordinates, p_param_name);
    const ideam::core::primitives::ParameterEnvelopePOD env{0u, env_vec.x, env_vec.y, env_vec.z};
    return ideam::core::primitives::clamp_parameter_envelope(env, p_value);
}

float ConstraintMatrixResource::sample_parameter(
        const godot::PackedStringArray &p_coordinates,
        const godot::StringName &p_param_name,
        int64_t p_seed) const {
    const godot::Vector3 env_vec = get_parameter_envelope(p_coordinates, p_param_name);
    const ideam::core::primitives::ParameterEnvelopePOD env{0u, env_vec.x, env_vec.y, env_vec.z};
    ideam::core::SeedStreamPOD rng(static_cast<uint64_t>(p_seed));
    return ideam::core::primitives::sample_parameter_envelope(env, rng);
}

void ConstraintMatrixResource::clear_matrix() {
    axes_.clear();
    cells_.clear();
    emit_changed();
}

} // namespace ideam::godot_ext
