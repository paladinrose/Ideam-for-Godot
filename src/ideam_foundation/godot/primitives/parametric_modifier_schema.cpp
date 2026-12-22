#include "godot/primitives/parametric_modifier_schema.h"

#include "core/utilities/hash_and_serialization.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace ideam::godot_ext {

namespace {

std::string _sn_to_std(const godot::StringName &p_name) {
    const godot::CharString utf8 = godot::String(p_name).utf8();
    return std::string(utf8.get_data(), static_cast<size_t>(utf8.length()));
}

} // namespace

void ParametricModifierSchema::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    BIND_ENUM_CONSTANT(FIELD_BOOL);
    BIND_ENUM_CONSTANT(FIELD_SCALAR);
    BIND_ENUM_CONSTANT(FIELD_INT);
    BIND_ENUM_CONSTANT(SCOPE_PROJECT_GLOBAL);
    BIND_ENUM_CONSTANT(SCOPE_LOCAL_OVERRIDE);

    ClassDB::bind_method(D_METHOD("set_schema_name", "name"), &ParametricModifierSchema::set_schema_name);
    ClassDB::bind_method(D_METHOD("get_schema_name"), &ParametricModifierSchema::get_schema_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "schema_name"), "set_schema_name", "get_schema_name");

    ClassDB::bind_method(D_METHOD("set_default_scope", "scope"), &ParametricModifierSchema::set_default_scope);
    ClassDB::bind_method(D_METHOD("get_default_scope"), &ParametricModifierSchema::get_default_scope);
    ADD_PROPERTY(
            PropertyInfo(Variant::INT, "default_scope", godot::PROPERTY_HINT_ENUM, "ProjectGlobal:0,LocalOverride:1"),
            "set_default_scope",
            "get_default_scope");

    ClassDB::bind_method(D_METHOD("set_fields", "fields"), &ParametricModifierSchema::set_fields);
    ClassDB::bind_method(D_METHOD("get_fields"), &ParametricModifierSchema::get_fields);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "fields"), "set_fields", "get_fields");

    ClassDB::bind_method(D_METHOD("set_active_values", "values"), &ParametricModifierSchema::set_active_values);
    ClassDB::bind_method(D_METHOD("get_active_values"), &ParametricModifierSchema::get_active_values);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "active_values"), "set_active_values", "get_active_values");

    ClassDB::bind_method(
            D_METHOD("define_bool_flag", "name", "default_value", "scope", "description"),
            &ParametricModifierSchema::define_bool_flag,
            DEFVAL(false),
            DEFVAL(static_cast<int>(SCOPE_PROJECT_GLOBAL)),
            DEFVAL(godot::String()));
    ClassDB::bind_method(
            D_METHOD("define_scalar_dial", "name", "min_value", "default_value", "max_value", "step", "scope", "description"),
            &ParametricModifierSchema::define_scalar_dial,
            DEFVAL(0.0f),
            DEFVAL(0.5f),
            DEFVAL(1.0f),
            DEFVAL(0.0f),
            DEFVAL(static_cast<int>(SCOPE_PROJECT_GLOBAL)),
            DEFVAL(godot::String()));
    ClassDB::bind_method(
            D_METHOD("define_int_dial", "name", "min_value", "default_value", "max_value", "scope", "description"),
            &ParametricModifierSchema::define_int_dial,
            DEFVAL(0),
            DEFVAL(0),
            DEFVAL(10),
            DEFVAL(static_cast<int>(SCOPE_PROJECT_GLOBAL)),
            DEFVAL(godot::String()));

    ClassDB::bind_method(D_METHOD("remove_field", "name"), &ParametricModifierSchema::remove_field);
    ClassDB::bind_method(D_METHOD("has_field", "name"), &ParametricModifierSchema::has_field);
    ClassDB::bind_method(D_METHOD("get_field_count"), &ParametricModifierSchema::get_field_count);
    ClassDB::bind_method(D_METHOD("get_field_names"), &ParametricModifierSchema::get_field_names);
    ClassDB::bind_method(D_METHOD("get_field_definition", "name"), &ParametricModifierSchema::get_field_definition);

    ClassDB::bind_method(D_METHOD("build_default_dictionary"), &ParametricModifierSchema::build_default_dictionary);
    ClassDB::bind_method(D_METHOD("validate_and_coerce", "overrides"), &ParametricModifierSchema::validate_and_coerce);
    ClassDB::bind_method(D_METHOD("merge_overrides", "base_values", "local_overrides"), &ParametricModifierSchema::merge_overrides);

    ClassDB::bind_method(D_METHOD("set_bool_value", "name", "value"), &ParametricModifierSchema::set_bool_value);
    ClassDB::bind_method(D_METHOD("get_bool_value", "name"), &ParametricModifierSchema::get_bool_value);
    ClassDB::bind_method(D_METHOD("set_scalar_value", "name", "value"), &ParametricModifierSchema::set_scalar_value);
    ClassDB::bind_method(D_METHOD("get_scalar_value", "name"), &ParametricModifierSchema::get_scalar_value);

    ClassDB::bind_method(
            D_METHOD("get_normalized_dial_vector", "values"),
            &ParametricModifierSchema::get_normalized_dial_vector,
            DEFVAL(godot::Dictionary()));
    ClassDB::bind_method(D_METHOD("clear_schema"), &ParametricModifierSchema::clear_schema);
}

int ParametricModifierSchema::_find_field_index(const godot::StringName &p_name) const {
    for (int i = 0; i < fields_.size(); ++i) {
        if (fields_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary d = fields_[i];
        if (godot::StringName(d.get("name", godot::StringName())) == p_name) {
            return i;
        }
    }
    return -1;
}

ideam::core::primitives::ModifierFieldPOD ParametricModifierSchema::_field_dict_to_pod(const godot::Dictionary &p_dict) const {
    using namespace ideam::core::primitives;
    ModifierFieldPOD pod;
    const godot::StringName name = p_dict.get("name", godot::StringName());
    pod.name_hash = ideam::core::hash_fnv1a_32(_sn_to_std(name));
    pod.kind = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_dict.get("kind", FIELD_SCALAR)), 0, 2));
    pod.scope = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_dict.get("scope", default_scope_)), 0, 1));
    pod.min_value = static_cast<float>(static_cast<double>(p_dict.get("min", 0.0)));
    pod.max_value = static_cast<float>(static_cast<double>(p_dict.get("max", 1.0)));
    pod.default_value = static_cast<float>(static_cast<double>(p_dict.get("default", 0.0)));
    pod.step = static_cast<float>(static_cast<double>(p_dict.get("step", 0.0)));
    pod.flags = kModifierFieldFlagActive;
    return pod;
}

godot::Variant ParametricModifierSchema::_coerce_field_value(
        const godot::Dictionary &p_field,
        const godot::Variant &p_raw) const {
    const auto pod = _field_dict_to_pod(p_field);
    float raw_f = pod.default_value;
    switch (p_raw.get_type()) {
        case godot::Variant::BOOL:
            raw_f = static_cast<bool>(p_raw) ? 1.0f : 0.0f;
            break;
        case godot::Variant::INT:
            raw_f = static_cast<float>(static_cast<int64_t>(p_raw));
            break;
        case godot::Variant::FLOAT:
            raw_f = static_cast<float>(static_cast<double>(p_raw));
            break;
        default:
            break;
    }

    const float sanitized = ideam::core::primitives::sanitize_modifier_value(pod, raw_f);
    switch (pod.kind) {
        case FIELD_BOOL:
            return sanitized >= 0.5f;
        case FIELD_INT:
            return static_cast<int64_t>(std::llround(sanitized));
        default:
            return sanitized;
    }
}

void ParametricModifierSchema::set_schema_name(const godot::String &p_name) {
    schema_name_ = p_name;
    emit_changed();
}

void ParametricModifierSchema::set_default_scope(int p_scope) {
    default_scope_ = std::clamp(p_scope, static_cast<int>(SCOPE_PROJECT_GLOBAL), static_cast<int>(SCOPE_LOCAL_OVERRIDE));
    emit_changed();
}

void ParametricModifierSchema::set_fields(const godot::Array &p_fields) {
    fields_ = p_fields;
    active_values_ = validate_and_coerce(active_values_);
    emit_changed();
}

void ParametricModifierSchema::set_active_values(const godot::Dictionary &p_values) {
    active_values_ = validate_and_coerce(p_values);
    emit_changed();
}

void ParametricModifierSchema::define_bool_flag(
        const godot::StringName &p_name,
        bool p_default_value,
        int p_scope,
        const godot::String &p_description) {
    godot::Dictionary d;
    d["name"] = p_name;
    d["kind"] = static_cast<int>(FIELD_BOOL);
    d["min"] = 0.0f;
    d["default"] = p_default_value ? 1.0f : 0.0f;
    d["max"] = 1.0f;
    d["step"] = 1.0f;
    d["scope"] = std::clamp(p_scope, 0, 1);
    d["description"] = p_description;

    const int idx = _find_field_index(p_name);
    if (idx >= 0) {
        fields_[idx] = d;
    } else {
        fields_.push_back(d);
    }
    const godot::String key = godot::String(p_name);
    if (!active_values_.has(key)) {
        active_values_[key] = p_default_value;
    } else {
        active_values_[key] = _coerce_field_value(d, active_values_[key]);
    }
    emit_changed();
}

void ParametricModifierSchema::define_scalar_dial(
        const godot::StringName &p_name,
        float p_min_value,
        float p_default_value,
        float p_max_value,
        float p_step,
        int p_scope,
        const godot::String &p_description) {
    const float lo = std::min(p_min_value, p_max_value);
    const float hi = std::max(p_min_value, p_max_value);
    godot::Dictionary d;
    d["name"] = p_name;
    d["kind"] = static_cast<int>(FIELD_SCALAR);
    d["min"] = lo;
    d["default"] = std::clamp(p_default_value, lo, hi);
    d["max"] = hi;
    d["step"] = std::max(0.0f, p_step);
    d["scope"] = std::clamp(p_scope, 0, 1);
    d["description"] = p_description;

    const int idx = _find_field_index(p_name);
    if (idx >= 0) {
        fields_[idx] = d;
    } else {
        fields_.push_back(d);
    }
    const godot::String key = godot::String(p_name);
    if (!active_values_.has(key)) {
        active_values_[key] = static_cast<float>(d["default"]);
    } else {
        active_values_[key] = _coerce_field_value(d, active_values_[key]);
    }
    emit_changed();
}

void ParametricModifierSchema::define_int_dial(
        const godot::StringName &p_name,
        int p_min_value,
        int p_default_value,
        int p_max_value,
        int p_scope,
        const godot::String &p_description) {
    const int lo = std::min(p_min_value, p_max_value);
    const int hi = std::max(p_min_value, p_max_value);
    godot::Dictionary d;
    d["name"] = p_name;
    d["kind"] = static_cast<int>(FIELD_INT);
    d["min"] = static_cast<float>(lo);
    d["default"] = static_cast<float>(std::clamp(p_default_value, lo, hi));
    d["max"] = static_cast<float>(hi);
    d["step"] = 1.0f;
    d["scope"] = std::clamp(p_scope, 0, 1);
    d["description"] = p_description;

    const int idx = _find_field_index(p_name);
    if (idx >= 0) {
        fields_[idx] = d;
    } else {
        fields_.push_back(d);
    }
    const godot::String key = godot::String(p_name);
    if (!active_values_.has(key)) {
        active_values_[key] = static_cast<int64_t>(std::clamp(p_default_value, lo, hi));
    } else {
        active_values_[key] = _coerce_field_value(d, active_values_[key]);
    }
    emit_changed();
}

bool ParametricModifierSchema::remove_field(const godot::StringName &p_name) {
    const int idx = _find_field_index(p_name);
    if (idx < 0) {
        return false;
    }
    fields_.remove_at(idx);
    active_values_.erase(godot::String(p_name));
    emit_changed();
    return true;
}

bool ParametricModifierSchema::has_field(const godot::StringName &p_name) const {
    return _find_field_index(p_name) >= 0;
}

int ParametricModifierSchema::get_field_count() const {
    return static_cast<int>(fields_.size());
}

godot::PackedStringArray ParametricModifierSchema::get_field_names() const {
    godot::PackedStringArray out;
    out.resize(fields_.size());
    for (int i = 0; i < fields_.size(); ++i) {
        if (fields_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = fields_[i];
            out.set(i, godot::String(d.get("name", "")));
        }
    }
    return out;
}

godot::Dictionary ParametricModifierSchema::get_field_definition(const godot::StringName &p_name) const {
    const int idx = _find_field_index(p_name);
    if (idx < 0) {
        return godot::Dictionary();
    }
    const godot::Dictionary d = fields_[idx];
    return d.duplicate(true);
}

godot::Dictionary ParametricModifierSchema::build_default_dictionary() const {
    godot::Dictionary out;
    for (int i = 0; i < fields_.size(); ++i) {
        if (fields_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary d = fields_[i];
        const godot::String key = godot::String(d.get("name", ""));
        out[key] = _coerce_field_value(d, d.get("default", 0.0));
    }
    return out;
}

godot::Dictionary ParametricModifierSchema::validate_and_coerce(const godot::Dictionary &p_overrides) const {
    godot::Dictionary out;
    for (int i = 0; i < fields_.size(); ++i) {
        if (fields_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary d = fields_[i];
        const godot::StringName sn = d.get("name", godot::StringName());
        const godot::String key = godot::String(sn);
        if (p_overrides.has(key)) {
            out[key] = _coerce_field_value(d, p_overrides[key]);
        } else if (p_overrides.has(sn)) {
            out[key] = _coerce_field_value(d, p_overrides[sn]);
        } else {
            out[key] = _coerce_field_value(d, d.get("default", 0.0));
        }
    }
    return out;
}

godot::Dictionary ParametricModifierSchema::merge_overrides(
        const godot::Dictionary &p_base_values,
        const godot::Dictionary &p_local_overrides) const {
    godot::Dictionary merged = p_base_values.duplicate(false);
    const godot::Array keys = p_local_overrides.keys();
    for (int i = 0; i < keys.size(); ++i) {
        const godot::Variant k = keys[i];
        merged[k] = p_local_overrides[k];
    }
    return validate_and_coerce(merged);
}

void ParametricModifierSchema::set_bool_value(const godot::StringName &p_name, bool p_value) {
    const int idx = _find_field_index(p_name);
    if (idx < 0) {
        return;
    }
    const godot::Dictionary d = fields_[idx];
    active_values_[godot::String(p_name)] = _coerce_field_value(d, p_value);
    emit_changed();
}

bool ParametricModifierSchema::get_bool_value(const godot::StringName &p_name) const {
    const godot::String key = godot::String(p_name);
    if (active_values_.has(key)) {
        return static_cast<bool>(active_values_[key]);
    }
    const int idx = _find_field_index(p_name);
    if (idx < 0) {
        return false;
    }
    const godot::Dictionary d = fields_[idx];
    return static_cast<double>(d.get("default", 0.0)) >= 0.5;
}

void ParametricModifierSchema::set_scalar_value(const godot::StringName &p_name, float p_value) {
    const int idx = _find_field_index(p_name);
    if (idx < 0) {
        return;
    }
    const godot::Dictionary d = fields_[idx];
    active_values_[godot::String(p_name)] = _coerce_field_value(d, p_value);
    emit_changed();
}

float ParametricModifierSchema::get_scalar_value(const godot::StringName &p_name) const {
    const godot::String key = godot::String(p_name);
    if (active_values_.has(key)) {
        const godot::Variant v = active_values_[key];
        if (v.get_type() == godot::Variant::BOOL) {
            return static_cast<bool>(v) ? 1.0f : 0.0f;
        }
        return static_cast<float>(static_cast<double>(v));
    }
    const int idx = _find_field_index(p_name);
    if (idx < 0) {
        return 0.0f;
    }
    const godot::Dictionary d = fields_[idx];
    return static_cast<float>(static_cast<double>(d.get("default", 0.0)));
}

godot::PackedFloat32Array ParametricModifierSchema::get_normalized_dial_vector(const godot::Dictionary &p_values) const {
    const godot::Dictionary resolved = p_values.is_empty()
        ? validate_and_coerce(active_values_)
        : validate_and_coerce(p_values);

    godot::PackedFloat32Array out;
    out.resize(fields_.size());
    for (int i = 0; i < fields_.size(); ++i) {
        float norm = 0.0f;
        if (fields_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = fields_[i];
            const auto pod = _field_dict_to_pod(d);
            const godot::String key = godot::String(d.get("name", ""));
            float v = pod.default_value;
            if (resolved.has(key)) {
                const godot::Variant rv = resolved[key];
                v = (rv.get_type() == godot::Variant::BOOL)
                    ? (static_cast<bool>(rv) ? 1.0f : 0.0f)
                    : static_cast<float>(static_cast<double>(rv));
            }
            norm = ideam::core::primitives::normalize_dial_value(pod, v);
        }
        out.set(i, norm);
    }
    return out;
}

void ParametricModifierSchema::clear_schema() {
    fields_.clear();
    active_values_.clear();
    emit_changed();
}

std::vector<ideam::core::primitives::ModifierFieldPOD> ParametricModifierSchema::compile_pods() const {
    std::vector<ideam::core::primitives::ModifierFieldPOD> pods;
    pods.reserve(static_cast<size_t>(fields_.size()));
    for (int i = 0; i < fields_.size(); ++i) {
        if (fields_[i].get_type() == godot::Variant::DICTIONARY) {
            pods.push_back(_field_dict_to_pod(fields_[i]));
        }
    }
    return pods;
}

} // namespace ideam::godot_ext
