#pragma once

/**
 * @file network_wire_field_resource.h
 * @brief Self-evident Godot `Resource` describing a single replicated field in a `NetworkWireSchemaResource`.
 */

#include "export.h"
#include "core/networking/networking_common.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Inspector-editable descriptor of one packed network wire field.
 */
class IDEAM_RUNTIME_SIM_API NetworkWireFieldResource : public godot::Resource {
    GDCLASS(NetworkWireFieldResource, godot::Resource)

public:
    enum FieldTypeConst : int64_t {
        FIELD_BOOL        = static_cast<int64_t>(core::WireFieldType::BOOL),
        FIELD_INT32       = static_cast<int64_t>(core::WireFieldType::INT32),
        FIELD_UINT32      = static_cast<int64_t>(core::WireFieldType::UINT32),
        FIELD_INT64       = static_cast<int64_t>(core::WireFieldType::INT64),
        FIELD_FLOAT32     = static_cast<int64_t>(core::WireFieldType::FLOAT32),
        FIELD_FLOAT64     = static_cast<int64_t>(core::WireFieldType::FLOAT64),
        FIELD_VECTOR2     = static_cast<int64_t>(core::WireFieldType::VECTOR2),
        FIELD_VECTOR3     = static_cast<int64_t>(core::WireFieldType::VECTOR3),
        FIELD_VECTOR4     = static_cast<int64_t>(core::WireFieldType::VECTOR4),
        FIELD_QUATERNION  = static_cast<int64_t>(core::WireFieldType::QUATERNION),
        FIELD_COLOR       = static_cast<int64_t>(core::WireFieldType::COLOR),
        FIELD_BYTES_FIXED = static_cast<int64_t>(core::WireFieldType::BYTES_FIXED)
    };

    enum QuantizationModeConst : int64_t {
        QUANT_RAW_IEEE_LE         = static_cast<int64_t>(core::WireQuantizationMode::RAW_IEEE_LE),
        QUANT_U8                  = static_cast<int64_t>(core::WireQuantizationMode::QUANTIZED_U8),
        QUANT_U16                 = static_cast<int64_t>(core::WireQuantizationMode::QUANTIZED_U16),
        QUANT_U32                 = static_cast<int64_t>(core::WireQuantizationMode::QUANTIZED_U32),
        QUANT_HALF_FLOAT_16       = static_cast<int64_t>(core::WireQuantizationMode::HALF_FLOAT_16),
        QUANT_SMALLEST_THREE_QUAT = static_cast<int64_t>(core::WireQuantizationMode::SMALLEST_THREE_QUAT),
        QUANT_VARINT_LEB128       = static_cast<int64_t>(core::WireQuantizationMode::VARINT_LEB128),
        QUANT_VARINT_ZIGZAG       = static_cast<int64_t>(core::WireQuantizationMode::VARINT_ZIGZAG),
        QUANT_FIXED_Q16_16        = static_cast<int64_t>(core::WireQuantizationMode::FIXED_POINT_Q16_16),
        QUANT_FIXED_Q32_32        = static_cast<int64_t>(core::WireQuantizationMode::FIXED_POINT_Q32_32)
    };

private:
    godot::String field_name_      = "position";
    int field_type_                = FIELD_VECTOR3;
    int quantization_mode_         = QUANT_U16;
    int fixed_byte_length_         = 4;
    float min_value_               = -1024.0f;
    float max_value_               = 1024.0f;
    float change_epsilon_          = 0.001f;
    float priority_weight_         = 1.0f;
    bool interpolate_              = true;
    bool deterministic_            = false;
    bool always_send_              = false;
    int dod_buffer_id_             = -1;
    int dod_column_offset_         = 0;
    int dod_column_stride_         = 0;
    godot::NodePath node_property_path_;

protected:
    static void _bind_methods();

public:
    NetworkWireFieldResource() = default;
    ~NetworkWireFieldResource() override = default;

    void set_field_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_field_name() const { return field_name_; }

    void set_field_type(int p_type);
    [[nodiscard]] int get_field_type() const { return field_type_; }

    void set_quantization_mode(int p_mode);
    [[nodiscard]] int get_quantization_mode() const { return quantization_mode_; }

    void set_fixed_byte_length(int p_bytes);
    [[nodiscard]] int get_fixed_byte_length() const { return fixed_byte_length_; }

    void set_min_value(float p_min);
    [[nodiscard]] float get_min_value() const { return min_value_; }

    void set_max_value(float p_max);
    [[nodiscard]] float get_max_value() const { return max_value_; }

    void set_change_epsilon(float p_eps);
    [[nodiscard]] float get_change_epsilon() const { return change_epsilon_; }

    void set_priority_weight(float p_weight);
    [[nodiscard]] float get_priority_weight() const { return priority_weight_; }

    void set_interpolate(bool p_interp);
    [[nodiscard]] bool get_interpolate() const { return interpolate_; }

    void set_deterministic(bool p_det);
    [[nodiscard]] bool get_deterministic() const { return deterministic_; }

    void set_always_send(bool p_always);
    [[nodiscard]] bool get_always_send() const { return always_send_; }

    void set_dod_buffer_id(int p_id);
    [[nodiscard]] int get_dod_buffer_id() const { return dod_buffer_id_; }

    void set_dod_column_offset(int p_offset);
    [[nodiscard]] int get_dod_column_offset() const { return dod_column_offset_; }

    void set_dod_column_stride(int p_stride);
    [[nodiscard]] int get_dod_column_stride() const { return dod_column_stride_; }

    void set_node_property_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_node_property_path() const { return node_property_path_; }

    [[nodiscard]] core::WireFieldDescPOD to_pod() const noexcept;
    [[nodiscard]] int get_wire_bit_width() const noexcept;
    [[nodiscard]] int get_raw_byte_size() const noexcept;
};

} // namespace ideam::godot_ext
