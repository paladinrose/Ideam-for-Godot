#include "godot/networking/network_wire_schema_resource.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <algorithm>
#include <vector>

namespace ideam::godot_ext {

namespace {

const char *field_type_label(int p_type) noexcept {
    switch (p_type) {
        case NetworkWireFieldResource::FIELD_BOOL:        return "bool";
        case NetworkWireFieldResource::FIELD_INT32:       return "int32";
        case NetworkWireFieldResource::FIELD_UINT32:      return "uint32";
        case NetworkWireFieldResource::FIELD_INT64:       return "int64";
        case NetworkWireFieldResource::FIELD_FLOAT32:     return "float32";
        case NetworkWireFieldResource::FIELD_FLOAT64:     return "float64";
        case NetworkWireFieldResource::FIELD_VECTOR2:     return "Vector2";
        case NetworkWireFieldResource::FIELD_VECTOR3:     return "Vector3";
        case NetworkWireFieldResource::FIELD_VECTOR4:     return "Vector4";
        case NetworkWireFieldResource::FIELD_QUATERNION:  return "Quaternion";
        case NetworkWireFieldResource::FIELD_COLOR:       return "Color";
        case NetworkWireFieldResource::FIELD_BYTES_FIXED: return "BytesFixed";
        default:                                          return "Unknown";
    }
}

const char *quant_mode_label(int p_q) noexcept {
    switch (p_q) {
        case NetworkWireFieldResource::QUANT_RAW_IEEE_LE:         return "RawIEEE";
        case NetworkWireFieldResource::QUANT_U8:                  return "U8";
        case NetworkWireFieldResource::QUANT_U16:                 return "U16";
        case NetworkWireFieldResource::QUANT_U32:                 return "U32";
        case NetworkWireFieldResource::QUANT_HALF_FLOAT_16:       return "Half16";
        case NetworkWireFieldResource::QUANT_SMALLEST_THREE_QUAT: return "Smallest3(48b)";
        case NetworkWireFieldResource::QUANT_VARINT_LEB128:       return "VarintU";
        case NetworkWireFieldResource::QUANT_VARINT_ZIGZAG:       return "ZigZag";
        case NetworkWireFieldResource::QUANT_FIXED_Q16_16:        return "Q16.16";
        case NetworkWireFieldResource::QUANT_FIXED_Q32_32:        return "Q32.32";
        default:                                                  return "Unknown";
    }
}

} // namespace

void NetworkWireSchemaResource::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("set_schema_name", "name"), &NetworkWireSchemaResource::set_schema_name);
    godot::ClassDB::bind_method(godot::D_METHOD("get_schema_name"), &NetworkWireSchemaResource::get_schema_name);
    godot::ClassDB::bind_method(godot::D_METHOD("set_deterministic_channel", "enabled"), &NetworkWireSchemaResource::set_deterministic_channel);
    godot::ClassDB::bind_method(godot::D_METHOD("get_deterministic_channel"), &NetworkWireSchemaResource::get_deterministic_channel);
    godot::ClassDB::bind_method(godot::D_METHOD("set_fields", "fields"), &NetworkWireSchemaResource::set_fields);
    godot::ClassDB::bind_method(godot::D_METHOD("get_fields"), &NetworkWireSchemaResource::get_fields);

    godot::ClassDB::bind_method(
        godot::D_METHOD("add_field", "name", "field_type", "quantization_mode", "min_value", "max_value", "epsilon", "node_path"),
        &NetworkWireSchemaResource::add_field,
        DEFVAL(NetworkWireFieldResource::QUANT_U16),
        DEFVAL(-1024.0f),
        DEFVAL(1024.0f),
        DEFVAL(0.001f),
        DEFVAL(godot::NodePath())
    );
    godot::ClassDB::bind_method(godot::D_METHOD("clear_fields"), &NetworkWireSchemaResource::clear_fields);
    godot::ClassDB::bind_method(godot::D_METHOD("get_field_count"), &NetworkWireSchemaResource::get_field_count);
    godot::ClassDB::bind_method(godot::D_METHOD("get_field", "index"), &NetworkWireSchemaResource::get_field);

    godot::ClassDB::bind_method(godot::D_METHOD("compile"), &NetworkWireSchemaResource::compile);
    godot::ClassDB::bind_method(godot::D_METHOD("get_schema_hash"), &NetworkWireSchemaResource::get_schema_hash);
    godot::ClassDB::bind_method(godot::D_METHOD("get_raw_entity_bytes"), &NetworkWireSchemaResource::get_raw_entity_bytes);
    godot::ClassDB::bind_method(godot::D_METHOD("get_max_wire_bytes_per_entity"), &NetworkWireSchemaResource::get_max_wire_bytes_per_entity);
    godot::ClassDB::bind_method(godot::D_METHOD("is_deterministic_safe"), &NetworkWireSchemaResource::is_deterministic_safe);
    godot::ClassDB::bind_method(godot::D_METHOD("describe_wire_layout"), &NetworkWireSchemaResource::describe_wire_layout);

    godot::ClassDB::bind_static_method("NetworkWireSchemaResource", godot::D_METHOD("create_transform_3d_schema"), &NetworkWireSchemaResource::create_transform_3d_schema);
    godot::ClassDB::bind_static_method("NetworkWireSchemaResource", godot::D_METHOD("create_transform_2d_schema"), &NetworkWireSchemaResource::create_transform_2d_schema);
    godot::ClassDB::bind_static_method("NetworkWireSchemaResource", godot::D_METHOD("create_rigidbody_state_schema"), &NetworkWireSchemaResource::create_rigidbody_state_schema);
    godot::ClassDB::bind_static_method("NetworkWireSchemaResource", godot::D_METHOD("create_character_state_schema"), &NetworkWireSchemaResource::create_character_state_schema);
    godot::ClassDB::bind_static_method("NetworkWireSchemaResource", godot::D_METHOD("create_deterministic_input_schema"), &NetworkWireSchemaResource::create_deterministic_input_schema);
    godot::ClassDB::bind_static_method(
        "NetworkWireSchemaResource",
        godot::D_METHOD("from_scene_replication_config", "config", "default_quantization"),
        &NetworkWireSchemaResource::from_scene_replication_config,
        DEFVAL(NetworkWireFieldResource::QUANT_U16)
    );

    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::STRING, "schema_name"), "set_schema_name", "get_schema_name");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "deterministic_channel"), "set_deterministic_channel", "get_deterministic_channel");
    ADD_PROPERTY(godot::PropertyInfo(
        godot::Variant::ARRAY, "fields", godot::PROPERTY_HINT_ARRAY_TYPE, "NetworkWireFieldResource"
    ), "set_fields", "get_fields");
}

void NetworkWireSchemaResource::_mark_dirty() {
    dirty_ = true;
    emit_changed();
}

void NetworkWireSchemaResource::set_schema_name(const godot::String &p_name) {
    schema_name_ = p_name;
    _mark_dirty();
}

void NetworkWireSchemaResource::set_deterministic_channel(bool p_enabled) {
    deterministic_channel_ = p_enabled;
    _mark_dirty();
}

void NetworkWireSchemaResource::set_fields(const godot::TypedArray<NetworkWireFieldResource> &p_fields) {
    fields_ = p_fields;
    _mark_dirty();
}

godot::Ref<NetworkWireFieldResource> NetworkWireSchemaResource::add_field(
    const godot::String &p_name,
    int p_field_type,
    int p_quantization_mode,
    float p_min_value,
    float p_max_value,
    float p_epsilon,
    const godot::NodePath &p_node_path
) {
    godot::Ref<NetworkWireFieldResource> field;
    field.instantiate();
    field->set_field_name(p_name);
    field->set_field_type(p_field_type);
    field->set_quantization_mode(p_quantization_mode);
    field->set_min_value(p_min_value);
    field->set_max_value(p_max_value);
    field->set_change_epsilon(p_epsilon);
    field->set_node_property_path(p_node_path);
    if (deterministic_channel_) {
        field->set_deterministic(true);
    }
    fields_.push_back(field);
    _mark_dirty();
    return field;
}

void NetworkWireSchemaResource::clear_fields() {
    fields_.clear();
    _mark_dirty();
}

int NetworkWireSchemaResource::get_field_count() const {
    return fields_.size();
}

godot::Ref<NetworkWireFieldResource> NetworkWireSchemaResource::get_field(int p_index) const {
    if (p_index < 0 || p_index >= fields_.size()) {
        return godot::Ref<NetworkWireFieldResource>();
    }
    return godot::Object::cast_to<NetworkWireFieldResource>(fields_[p_index]);
}

bool NetworkWireSchemaResource::compile() const {
    std::vector<core::WireFieldDescPOD> pods;
    pods.reserve(static_cast<size_t>(fields_.size()));
    for (int i = 0; i < fields_.size(); ++i) {
        godot::Ref<NetworkWireFieldResource> f = godot::Object::cast_to<NetworkWireFieldResource>(fields_[i]);
        if (f.is_valid()) {
            pods.push_back(f->to_pod());
        }
    }
    const bool ok = core::networking::compile_wire_schema(pods, compiled_cache_);
    dirty_ = false;
    return ok;
}

const core::networking::WireSchemaCompiled &NetworkWireSchemaResource::get_compiled() const {
    if (dirty_) {
        compile();
    }
    return compiled_cache_;
}

int64_t NetworkWireSchemaResource::get_schema_hash() const {
    return static_cast<int64_t>(get_compiled().schema_hash);
}

int NetworkWireSchemaResource::get_raw_entity_bytes() const {
    return static_cast<int>(get_compiled().raw_entity_bytes);
}

int NetworkWireSchemaResource::get_max_wire_bytes_per_entity() const {
    const auto &c = get_compiled();
    const uint32_t total_bits = 64u + static_cast<uint32_t>(c.fields.size()) + c.max_wire_bits_per_entity;
    return static_cast<int>((total_bits + 7u) >> 3);
}

bool NetworkWireSchemaResource::is_deterministic_safe() const {
    return get_compiled().deterministic_safe;
}

godot::String NetworkWireSchemaResource::describe_wire_layout() const {
    const auto &c = get_compiled();
    godot::String out = godot::vformat(
        "Schema '%s' | Hash: 0x%X | Fields: %d | Raw: %d B | Max Wire: %d B/entity | Deterministic: %s\n",
        schema_name_,
        static_cast<uint64_t>(c.schema_hash),
        static_cast<int>(c.fields.size()),
        static_cast<int>(c.raw_entity_bytes),
        get_max_wire_bytes_per_entity(),
        c.deterministic_safe ? "Yes" : "No"
    );
    for (int i = 0; i < fields_.size(); ++i) {
        godot::Ref<NetworkWireFieldResource> f = get_field(i);
        if (f.is_null()) {
            continue;
        }
        out += godot::vformat(
            "  [%d] %-18s | %-10s | %-14s | %3d bits (raw %2d B) | eps=%.5f\n",
            i,
            f->get_field_name(),
            field_type_label(f->get_field_type()),
            quant_mode_label(f->get_quantization_mode()),
            f->get_wire_bit_width(),
            f->get_raw_byte_size(),
            f->get_change_epsilon()
        );
    }
    return out;
}

godot::Ref<NetworkWireSchemaResource> NetworkWireSchemaResource::create_transform_3d_schema() {
    godot::Ref<NetworkWireSchemaResource> s;
    s.instantiate();
    s->set_schema_name("Transform3D_Quantized");
    s->add_field("position", NetworkWireFieldResource::FIELD_VECTOR3, NetworkWireFieldResource::QUANT_U16, -2048.0f, 2048.0f, 0.002f, godot::NodePath(":position"));
    s->add_field("rotation", NetworkWireFieldResource::FIELD_QUATERNION, NetworkWireFieldResource::QUANT_SMALLEST_THREE_QUAT, -1.0f, 1.0f, 0.0005f, godot::NodePath(":quaternion"));
    s->compile();
    return s;
}

godot::Ref<NetworkWireSchemaResource> NetworkWireSchemaResource::create_transform_2d_schema() {
    godot::Ref<NetworkWireSchemaResource> s;
    s.instantiate();
    s->set_schema_name("Transform2D_Quantized");
    s->add_field("position", NetworkWireFieldResource::FIELD_VECTOR2, NetworkWireFieldResource::QUANT_U16, -4096.0f, 4096.0f, 0.005f, godot::NodePath(":position"));
    s->add_field("rotation", NetworkWireFieldResource::FIELD_FLOAT32, NetworkWireFieldResource::QUANT_U16, -3.141593f, 3.141593f, 0.001f, godot::NodePath(":rotation"));
    s->compile();
    return s;
}

godot::Ref<NetworkWireSchemaResource> NetworkWireSchemaResource::create_rigidbody_state_schema() {
    godot::Ref<NetworkWireSchemaResource> s;
    s.instantiate();
    s->set_schema_name("RigidBody3D_State");
    s->add_field("position", NetworkWireFieldResource::FIELD_VECTOR3, NetworkWireFieldResource::QUANT_U16, -2048.0f, 2048.0f, 0.001f, godot::NodePath(":position"));
    s->add_field("rotation", NetworkWireFieldResource::FIELD_QUATERNION, NetworkWireFieldResource::QUANT_SMALLEST_THREE_QUAT, -1.0f, 1.0f, 0.0005f, godot::NodePath(":quaternion"));
    s->add_field("linear_velocity", NetworkWireFieldResource::FIELD_VECTOR3, NetworkWireFieldResource::QUANT_HALF_FLOAT_16, -512.0f, 512.0f, 0.01f, godot::NodePath(":linear_velocity"));
    s->add_field("angular_velocity", NetworkWireFieldResource::FIELD_VECTOR3, NetworkWireFieldResource::QUANT_HALF_FLOAT_16, -128.0f, 128.0f, 0.01f, godot::NodePath(":angular_velocity"));
    s->compile();
    return s;
}

godot::Ref<NetworkWireSchemaResource> NetworkWireSchemaResource::create_character_state_schema() {
    godot::Ref<NetworkWireSchemaResource> s;
    s.instantiate();
    s->set_schema_name("Character_State");
    s->add_field("position", NetworkWireFieldResource::FIELD_VECTOR3, NetworkWireFieldResource::QUANT_U16, -2048.0f, 2048.0f, 0.002f, godot::NodePath(":position"));
    s->add_field("velocity", NetworkWireFieldResource::FIELD_VECTOR3, NetworkWireFieldResource::QUANT_HALF_FLOAT_16, -128.0f, 128.0f, 0.01f, godot::NodePath(":velocity"));
    s->add_field("yaw", NetworkWireFieldResource::FIELD_FLOAT32, NetworkWireFieldResource::QUANT_U16, -3.141593f, 3.141593f, 0.001f);
    s->add_field("action_flags", NetworkWireFieldResource::FIELD_UINT32, NetworkWireFieldResource::QUANT_VARINT_LEB128, 0.0f, 1.0f, 0.0f);
    s->add_field("health", NetworkWireFieldResource::FIELD_FLOAT32, NetworkWireFieldResource::QUANT_U16, 0.0f, 1000.0f, 0.05f);
    s->compile();
    return s;
}

godot::Ref<NetworkWireSchemaResource> NetworkWireSchemaResource::create_deterministic_input_schema() {
    godot::Ref<NetworkWireSchemaResource> s;
    s.instantiate();
    s->set_schema_name("Deterministic_Lockstep_Input");
    s->set_deterministic_channel(true);
    s->add_field("move_axis", NetworkWireFieldResource::FIELD_VECTOR3, NetworkWireFieldResource::QUANT_FIXED_Q16_16, -1.0f, 1.0f, 0.0f);
    s->add_field("aim_axis", NetworkWireFieldResource::FIELD_VECTOR2, NetworkWireFieldResource::QUANT_FIXED_Q16_16, -1.0f, 1.0f, 0.0f);
    s->add_field("buttons", NetworkWireFieldResource::FIELD_UINT32, NetworkWireFieldResource::QUANT_VARINT_LEB128, 0.0f, 1.0f, 0.0f);
    s->compile();
    return s;
}

godot::Ref<NetworkWireSchemaResource> NetworkWireSchemaResource::from_scene_replication_config(
    const godot::Ref<godot::SceneReplicationConfig> &p_config,
    int p_default_quantization
) {
    godot::Ref<NetworkWireSchemaResource> s;
    s.instantiate();
    s->set_schema_name("SceneReplicationBridge");
    if (p_config.is_null()) {
        return s;
    }
    const godot::TypedArray<godot::NodePath> props = p_config->get_properties();
    for (int i = 0; i < props.size(); ++i) {
        const godot::NodePath np = props[i];
        const godot::String np_str = godot::String(np);
        int ftype = NetworkWireFieldResource::FIELD_FLOAT32;
        int qmode = p_default_quantization;
        if (np_str.contains("position") || np_str.contains("velocity") || np_str.contains("scale")) {
            ftype = NetworkWireFieldResource::FIELD_VECTOR3;
        } else if (np_str.contains("quaternion")) {
            ftype = NetworkWireFieldResource::FIELD_QUATERNION;
            qmode = NetworkWireFieldResource::QUANT_SMALLEST_THREE_QUAT;
        } else if (np_str.contains("rotation")) {
            ftype = NetworkWireFieldResource::FIELD_VECTOR3;
        } else if (np_str.contains("color")) {
            ftype = NetworkWireFieldResource::FIELD_COLOR;
            qmode = NetworkWireFieldResource::QUANT_U8;
        }
        const godot::String fname = np_str.replace(":", "_").replace("/", "_");
        auto f = s->add_field(fname, ftype, qmode, -2048.0f, 2048.0f, 0.001f, np);
        if (p_config->property_get_replication_mode(np) == godot::SceneReplicationConfig::REPLICATION_MODE_ALWAYS) {
            f->set_always_send(true);
        }
    }
    s->compile();
    return s;
}

} // namespace ideam::godot_ext
