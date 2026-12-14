#include "godot/networking/network_wire_field_resource.h"

#include "core/utilities/hash_and_serialization.h"

#include <godot_cpp/variant/char_string.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void NetworkWireFieldResource::_bind_methods() {
    BIND_CONSTANT(FIELD_BOOL);
    BIND_CONSTANT(FIELD_INT32);
    BIND_CONSTANT(FIELD_UINT32);
    BIND_CONSTANT(FIELD_INT64);
    BIND_CONSTANT(FIELD_FLOAT32);
    BIND_CONSTANT(FIELD_FLOAT64);
    BIND_CONSTANT(FIELD_VECTOR2);
    BIND_CONSTANT(FIELD_VECTOR3);
    BIND_CONSTANT(FIELD_VECTOR4);
    BIND_CONSTANT(FIELD_QUATERNION);
    BIND_CONSTANT(FIELD_COLOR);
    BIND_CONSTANT(FIELD_BYTES_FIXED);

    BIND_CONSTANT(QUANT_RAW_IEEE_LE);
    BIND_CONSTANT(QUANT_U8);
    BIND_CONSTANT(QUANT_U16);
    BIND_CONSTANT(QUANT_U32);
    BIND_CONSTANT(QUANT_HALF_FLOAT_16);
    BIND_CONSTANT(QUANT_SMALLEST_THREE_QUAT);
    BIND_CONSTANT(QUANT_VARINT_LEB128);
    BIND_CONSTANT(QUANT_VARINT_ZIGZAG);
    BIND_CONSTANT(QUANT_FIXED_Q16_16);
    BIND_CONSTANT(QUANT_FIXED_Q32_32);

    godot::ClassDB::bind_method(godot::D_METHOD("set_field_name", "name"), &NetworkWireFieldResource::set_field_name);
    godot::ClassDB::bind_method(godot::D_METHOD("get_field_name"), &NetworkWireFieldResource::get_field_name);
    godot::ClassDB::bind_method(godot::D_METHOD("set_field_type", "type"), &NetworkWireFieldResource::set_field_type);
    godot::ClassDB::bind_method(godot::D_METHOD("get_field_type"), &NetworkWireFieldResource::get_field_type);
    godot::ClassDB::bind_method(godot::D_METHOD("set_quantization_mode", "mode"), &NetworkWireFieldResource::set_quantization_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("get_quantization_mode"), &NetworkWireFieldResource::get_quantization_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("set_fixed_byte_length", "bytes"), &NetworkWireFieldResource::set_fixed_byte_length);
    godot::ClassDB::bind_method(godot::D_METHOD("get_fixed_byte_length"), &NetworkWireFieldResource::get_fixed_byte_length);
    godot::ClassDB::bind_method(godot::D_METHOD("set_min_value", "min_value"), &NetworkWireFieldResource::set_min_value);
    godot::ClassDB::bind_method(godot::D_METHOD("get_min_value"), &NetworkWireFieldResource::get_min_value);
    godot::ClassDB::bind_method(godot::D_METHOD("set_max_value", "max_value"), &NetworkWireFieldResource::set_max_value);
    godot::ClassDB::bind_method(godot::D_METHOD("get_max_value"), &NetworkWireFieldResource::get_max_value);
    godot::ClassDB::bind_method(godot::D_METHOD("set_change_epsilon", "epsilon"), &NetworkWireFieldResource::set_change_epsilon);
    godot::ClassDB::bind_method(godot::D_METHOD("get_change_epsilon"), &NetworkWireFieldResource::get_change_epsilon);
    godot::ClassDB::bind_method(godot::D_METHOD("set_priority_weight", "weight"), &NetworkWireFieldResource::set_priority_weight);
    godot::ClassDB::bind_method(godot::D_METHOD("get_priority_weight"), &NetworkWireFieldResource::get_priority_weight);
    godot::ClassDB::bind_method(godot::D_METHOD("set_interpolate", "enabled"), &NetworkWireFieldResource::set_interpolate);
    godot::ClassDB::bind_method(godot::D_METHOD("get_interpolate"), &NetworkWireFieldResource::get_interpolate);
    godot::ClassDB::bind_method(godot::D_METHOD("set_deterministic", "enabled"), &NetworkWireFieldResource::set_deterministic);
    godot::ClassDB::bind_method(godot::D_METHOD("get_deterministic"), &NetworkWireFieldResource::get_deterministic);
    godot::ClassDB::bind_method(godot::D_METHOD("set_always_send", "enabled"), &NetworkWireFieldResource::set_always_send);
    godot::ClassDB::bind_method(godot::D_METHOD("get_always_send"), &NetworkWireFieldResource::get_always_send);
    godot::ClassDB::bind_method(godot::D_METHOD("set_dod_buffer_id", "buffer_id"), &NetworkWireFieldResource::set_dod_buffer_id);
    godot::ClassDB::bind_method(godot::D_METHOD("get_dod_buffer_id"), &NetworkWireFieldResource::get_dod_buffer_id);
    godot::ClassDB::bind_method(godot::D_METHOD("set_dod_column_offset", "offset"), &NetworkWireFieldResource::set_dod_column_offset);
    godot::ClassDB::bind_method(godot::D_METHOD("get_dod_column_offset"), &NetworkWireFieldResource::get_dod_column_offset);
    godot::ClassDB::bind_method(godot::D_METHOD("set_dod_column_stride", "stride"), &NetworkWireFieldResource::set_dod_column_stride);
    godot::ClassDB::bind_method(godot::D_METHOD("get_dod_column_stride"), &NetworkWireFieldResource::get_dod_column_stride);
    godot::ClassDB::bind_method(godot::D_METHOD("set_node_property_path", "path"), &NetworkWireFieldResource::set_node_property_path);
    godot::ClassDB::bind_method(godot::D_METHOD("get_node_property_path"), &NetworkWireFieldResource::get_node_property_path);
    godot::ClassDB::bind_method(godot::D_METHOD("get_wire_bit_width"), &NetworkWireFieldResource::get_wire_bit_width);
    godot::ClassDB::bind_method(godot::D_METHOD("get_raw_byte_size"), &NetworkWireFieldResource::get_raw_byte_size);

    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::STRING, "field_name"), "set_field_name", "get_field_name");
    ADD_PROPERTY(godot::PropertyInfo(
        godot::Variant::INT, "field_type", godot::PROPERTY_HINT_ENUM,
        "Bool,Int32,UInt32,Int64,Float32,Float64,Vector2,Vector3,Vector4,Quaternion,Color,BytesFixed"
    ), "set_field_type", "get_field_type");
    ADD_PROPERTY(godot::PropertyInfo(
        godot::Variant::INT, "quantization_mode", godot::PROPERTY_HINT_ENUM,
        "Raw IEEE LE,Quantized U8,Quantized U16,Quantized U32,Half Float 16,Smallest-3 Quat,Varint LEB128,Varint ZigZag,Fixed Q16.16,Fixed Q32.32"
    ), "set_quantization_mode", "get_quantization_mode");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "fixed_byte_length", godot::PROPERTY_HINT_RANGE, "1,512,1"), "set_fixed_byte_length", "get_fixed_byte_length");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "min_value"), "set_min_value", "get_min_value");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "max_value"), "set_max_value", "get_max_value");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "change_epsilon"), "set_change_epsilon", "get_change_epsilon");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "priority_weight"), "set_priority_weight", "get_priority_weight");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "interpolate"), "set_interpolate", "get_interpolate");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "deterministic"), "set_deterministic", "get_deterministic");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "always_send"), "set_always_send", "get_always_send");
    ADD_GROUP("Bindings", "");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "dod_buffer_id"), "set_dod_buffer_id", "get_dod_buffer_id");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "dod_column_offset"), "set_dod_column_offset", "get_dod_column_offset");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "dod_column_stride"), "set_dod_column_stride", "get_dod_column_stride");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::NODE_PATH, "node_property_path"), "set_node_property_path", "get_node_property_path");
}

void NetworkWireFieldResource::set_field_name(const godot::String &p_name) { field_name_ = p_name; emit_changed(); }
void NetworkWireFieldResource::set_field_type(int p_type) { field_type_ = std::clamp(p_type, 0, 11); emit_changed(); }
void NetworkWireFieldResource::set_quantization_mode(int p_mode) { quantization_mode_ = std::clamp(p_mode, 0, 9); emit_changed(); }
void NetworkWireFieldResource::set_fixed_byte_length(int p_bytes) { fixed_byte_length_ = std::clamp(p_bytes, 1, 512); emit_changed(); }
void NetworkWireFieldResource::set_min_value(float p_min) { min_value_ = p_min; emit_changed(); }
void NetworkWireFieldResource::set_max_value(float p_max) { max_value_ = p_max; emit_changed(); }
void NetworkWireFieldResource::set_change_epsilon(float p_eps) { change_epsilon_ = std::max(0.0f, p_eps); emit_changed(); }
void NetworkWireFieldResource::set_priority_weight(float p_weight) { priority_weight_ = std::max(0.0f, p_weight); emit_changed(); }
void NetworkWireFieldResource::set_interpolate(bool p_interp) { interpolate_ = p_interp; emit_changed(); }
void NetworkWireFieldResource::set_deterministic(bool p_det) { deterministic_ = p_det; emit_changed(); }
void NetworkWireFieldResource::set_always_send(bool p_always) { always_send_ = p_always; emit_changed(); }
void NetworkWireFieldResource::set_dod_buffer_id(int p_id) { dod_buffer_id_ = p_id; emit_changed(); }
void NetworkWireFieldResource::set_dod_column_offset(int p_offset) { dod_column_offset_ = std::max(0, p_offset); emit_changed(); }
void NetworkWireFieldResource::set_dod_column_stride(int p_stride) { dod_column_stride_ = std::max(0, p_stride); emit_changed(); }
void NetworkWireFieldResource::set_node_property_path(const godot::NodePath &p_path) { node_property_path_ = p_path; emit_changed(); }

core::WireFieldDescPOD NetworkWireFieldResource::to_pod() const noexcept {
    core::WireFieldDescPOD pod{};
    const godot::CharString utf8 = field_name_.utf8();
    pod.field_hash        = core::hash_fnv1a_64(std::string_view(utf8.get_data(), static_cast<size_t>(utf8.length())));
    pod.field_type        = static_cast<uint8_t>(field_type_);
    pod.quantization_mode = static_cast<uint8_t>(quantization_mode_);
    pod.component_count   = core::wire_field_component_count(static_cast<core::WireFieldType>(field_type_));
    pod.fixed_byte_len    = static_cast<uint16_t>(std::max(1, fixed_byte_length_));
    pod.min_value         = min_value_;
    pod.max_value         = (max_value_ > min_value_) ? max_value_ : (min_value_ + 1.0f);
    pod.change_epsilon    = change_epsilon_;
    pod.priority_weight   = priority_weight_;
    pod.dod_buffer_id     = (dod_buffer_id_ >= 0) ? static_cast<uint32_t>(dod_buffer_id_) : core::INVALID_ID;
    pod.dod_column_offset = static_cast<uint32_t>(std::max(0, dod_column_offset_));
    pod.dod_column_stride = static_cast<uint32_t>(std::max(0, dod_column_stride_));
    pod.flags = (interpolate_ ? core::WIRE_FIELD_INTERPOLATE : 0u) |
                (deterministic_ ? core::WIRE_FIELD_DETERMINISTIC : 0u) |
                (always_send_ ? core::WIRE_FIELD_ALWAYS_SEND : 0u);
    return pod;
}

int NetworkWireFieldResource::get_wire_bit_width() const noexcept {
    return static_cast<int>(core::wire_field_max_bit_width(to_pod()));
}

int NetworkWireFieldResource::get_raw_byte_size() const noexcept {
    return static_cast<int>(core::wire_field_raw_byte_size(
        static_cast<core::WireFieldType>(field_type_),
        static_cast<uint16_t>(std::max(1, fixed_byte_length_))
    ));
}

} // namespace ideam::godot_ext
