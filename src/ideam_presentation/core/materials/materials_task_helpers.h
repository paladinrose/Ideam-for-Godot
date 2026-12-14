#pragma once

/**
 * @file materials_task_helpers.h
 * @brief Shared DRY grant-resolution, bounds-checked shader uniform decoding, selection
 *        mutation, and UI property helpers for `ideam_presentation/core/materials/` task logics.
 *
 * Intentionally NOT named `*_logic.h` so `scripts/generate_registries.py` does not
 * scan it as a task logic header.
 */

#include "core/materials/materials_common.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace ideam::core::materials::detail {

[[nodiscard]] inline const GrantPartPOD *resolve_primary_grant_part(
    const TaskContextPOD &p_ctx,
    uint32_t p_buf_id
) noexcept {
    if (p_buf_id != INVALID_ID) {
        return p_ctx.get_grant_part(p_buf_id);
    }
    if (p_ctx.grant && p_ctx.grant->part_count > 0) {
        return &p_ctx.grant->parts[0];
    }
    return nullptr;
}

template <QueryOp Op>
inline void apply_query_selection_match(
    MemoryBufferSelectionPOD &r_sel,
    const TaskContextPOD &p_ctx,
    uint32_t p_buf_id,
    int64_t p_idx,
    bool p_matched
) noexcept {
    if (p_idx < 0 || p_idx >= r_sel.capacity) {
        return;
    }
    if constexpr (Op == QueryOp::CULL) {
        if (!p_matched && r_sel.mode == SelectionMode::DENSE && r_sel.data.bitset) {
            const uint64_t word = static_cast<uint64_t>(p_idx) >> 6;
            const uint64_t bit  = 1ULL << (p_idx & 63);
            if (r_sel.data.bitset[word] & bit) {
                r_sel.data.bitset[word] &= ~bit;
                r_sel.element_count = std::max<int64_t>(0, r_sel.element_count - 1);
            }
        }
    } else if constexpr (Op == QueryOp::ADD) {
        if (p_matched) {
            p_ctx.queue_selection_command(p_buf_id, p_idx);
            if (r_sel.mode == SelectionMode::DENSE && r_sel.data.bitset) {
                const uint64_t word = static_cast<uint64_t>(p_idx) >> 6;
                const uint64_t bit  = 1ULL << (p_idx & 63);
                if (!(r_sel.data.bitset[word] & bit)) {
                    r_sel.data.bitset[word] |= bit;
                    r_sel.element_count++;
                }
            }
        }
    }
}

[[nodiscard]] inline uint32_t shader_value_byte_size(ShaderUniformValueType p_type) noexcept {
    switch (p_type) {
        case ShaderUniformValueType::FLOAT32: return static_cast<uint32_t>(sizeof(float));
        case ShaderUniformValueType::INT32:   return static_cast<uint32_t>(sizeof(int32_t));
        case ShaderUniformValueType::VECTOR2: return static_cast<uint32_t>(sizeof(godot::Vector2));
        case ShaderUniformValueType::VECTOR3: return static_cast<uint32_t>(sizeof(godot::Vector3));
        case ShaderUniformValueType::VECTOR4: return static_cast<uint32_t>(sizeof(godot::Vector4));
        case ShaderUniformValueType::COLOR:   return static_cast<uint32_t>(sizeof(godot::Color));
        default:                              return 0u;
    }
}

[[nodiscard]] inline godot::Variant read_shader_uniform_variant(
    const GrantPartPOD &p_val_part,
    int64_t p_idx,
    ShaderUniformValueType p_type
) noexcept {
    if (!p_val_part.raw_base_ptr || p_idx < 0) {
        return godot::Variant();
    }
    const uint32_t elem_size = shader_value_byte_size(p_type);
    if (elem_size == 0u) {
        return godot::Variant();
    }
    const uint32_t stride = std::max<uint32_t>(elem_size, p_val_part.element_stride);
    const size_t offset   = static_cast<size_t>(p_idx) * static_cast<size_t>(stride);
    if (offset + elem_size > p_val_part.capacity_bytes) {
        return godot::Variant();
    }

    const uint8_t *ptr = p_val_part.raw_base_ptr + offset;
    switch (p_type) {
        case ShaderUniformValueType::FLOAT32: {
            float v = 0.0f;
            std::memcpy(&v, ptr, sizeof(v));
            return v;
        }
        case ShaderUniformValueType::INT32: {
            int32_t v = 0;
            std::memcpy(&v, ptr, sizeof(v));
            return v;
        }
        case ShaderUniformValueType::VECTOR2: {
            godot::Vector2 v;
            std::memcpy(&v, ptr, sizeof(v));
            return v;
        }
        case ShaderUniformValueType::VECTOR3: {
            godot::Vector3 v;
            std::memcpy(&v, ptr, sizeof(v));
            return v;
        }
        case ShaderUniformValueType::VECTOR4: {
            godot::Vector4 v;
            std::memcpy(&v, ptr, sizeof(v));
            return v;
        }
        case ShaderUniformValueType::COLOR: {
            godot::Color v;
            std::memcpy(&v, ptr, sizeof(v));
            return v;
        }
        default:
            return godot::Variant();
    }
}

[[nodiscard]] inline godot::RID decode_rid_variant(const godot::Variant &p_v) noexcept {
    godot::RID out;
    if (p_v.get_type() == godot::Variant::RID) {
        out = p_v;
    } else if (p_v.get_type() == godot::Variant::INT) {
        const uint64_t raw = static_cast<uint64_t>(static_cast<int64_t>(p_v));
        std::memcpy(&out, &raw, sizeof(uint64_t));
    }
    return out;
}

inline void add_buffer_ui_prop(godot::Array &r_props, const char *p_name) {
    godot::Dictionary d;
    d["name"]        = p_name;
    d["type"]        = godot::Variant::INT;
    d["hint_string"] = "buffer_option";
    r_props.push_back(d);
}

inline void add_basic_ui_prop(
    godot::Array &r_props,
    const char *p_name,
    godot::Variant::Type p_type,
    const godot::Variant &p_default
) {
    godot::Dictionary d;
    d["name"]    = p_name;
    d["type"]    = static_cast<int>(p_type);
    d["default"] = p_default;
    r_props.push_back(d);
}

inline void add_shader_value_type_ui_prop(godot::Array &r_props, const char *p_name = "value_type") {
    godot::Dictionary d;
    d["name"]        = p_name;
    d["type"]        = godot::Variant::INT;
    d["hint"]        = godot::PROPERTY_HINT_ENUM;
    d["hint_string"] = "Float32:0,Int32:1,Vector2:2,Vector3:3,Vector4:4,Color:5";
    r_props.push_back(d);
}

} // namespace ideam::core::materials::detail
