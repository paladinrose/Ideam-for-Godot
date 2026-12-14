#pragma once

/**
 * @file lighting_task_helpers.h
 * @brief Shared DRY grant-resolution, bounds-checked buffer readers, selection mutation,
 *        and UI property helpers for `ideam_presentation/core/lighting/` task logics.
 *
 * Intentionally NOT named `*_logic.h` so `scripts/generate_registries.py` does not
 * scan it as a task logic header.
 */

#include "core/lighting/lighting_common.h"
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
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace ideam::core::lighting::detail {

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

[[nodiscard]] inline bool is_selection_active_at(
    const MemoryBufferSelectionPOD &p_sel,
    int64_t p_idx
) noexcept {
    if (p_idx < 0) {
        return false;
    }
    if (p_sel.mode == SelectionMode::DENSE && p_sel.data.bitset && p_idx < p_sel.capacity) {
        const uint64_t word = static_cast<uint64_t>(p_idx) >> 6;
        const uint64_t bit  = 1ULL << (p_idx & 63);
        return (p_sel.data.bitset[word] & bit) != 0ULL;
    }
    return true;
}

[[nodiscard]] inline godot::RID decode_rid_u64(uint64_t p_raw) noexcept {
    godot::RID out;
    if (p_raw != 0ULL) {
        std::memcpy(&out, &p_raw, sizeof(uint64_t));
    }
    return out;
}

[[nodiscard]] inline bool read_float_elem(
    const GrantPartPOD &p_part,
    int64_t p_idx,
    float &r_out
) noexcept {
    if (!p_part.raw_base_ptr || p_idx < 0) {
        return false;
    }
    const uint32_t stride = std::max<uint32_t>(sizeof(float), p_part.element_stride);
    const size_t offset = static_cast<size_t>(p_idx) * static_cast<size_t>(stride);
    if (offset + sizeof(float) > p_part.capacity_bytes) {
        return false;
    }
    std::memcpy(&r_out, p_part.raw_base_ptr + offset, sizeof(float));
    return true;
}

[[nodiscard]] inline bool read_vec3_elem(
    const GrantPartPOD &p_part,
    int64_t p_idx,
    godot::Vector3 &r_out
) noexcept {
    if (!p_part.raw_base_ptr || p_idx < 0) {
        return false;
    }
    const uint32_t stride = std::max<uint32_t>(sizeof(godot::Vector3), p_part.element_stride);
    const size_t offset = static_cast<size_t>(p_idx) * static_cast<size_t>(stride);
    if (offset + sizeof(godot::Vector3) > p_part.capacity_bytes) {
        return false;
    }
    std::memcpy(&r_out, p_part.raw_base_ptr + offset, sizeof(godot::Vector3));
    return true;
}

[[nodiscard]] inline bool read_vec4_elem(
    const GrantPartPOD &p_part,
    int64_t p_idx,
    godot::Vector4 &r_out
) noexcept {
    if (!p_part.raw_base_ptr || p_idx < 0) {
        return false;
    }
    const uint32_t stride = std::max<uint32_t>(sizeof(godot::Vector4), p_part.element_stride);
    const size_t offset = static_cast<size_t>(p_idx) * static_cast<size_t>(stride);
    if (offset + sizeof(godot::Vector4) > p_part.capacity_bytes) {
        return false;
    }
    std::memcpy(&r_out, p_part.raw_base_ptr + offset, sizeof(godot::Vector4));
    return true;
}

[[nodiscard]] inline bool read_color_elem(
    const GrantPartPOD &p_part,
    int64_t p_idx,
    godot::Color &r_out
) noexcept {
    if (!p_part.raw_base_ptr || p_idx < 0) {
        return false;
    }
    const uint32_t elem_size = std::min<uint32_t>(
        sizeof(godot::Color),
        std::max<uint32_t>(sizeof(godot::Vector3), p_part.element_stride)
    );
    const uint32_t stride = std::max<uint32_t>(elem_size, p_part.element_stride);
    const size_t offset = static_cast<size_t>(p_idx) * static_cast<size_t>(stride);
    if (offset + elem_size > p_part.capacity_bytes) {
        return false;
    }
    if (elem_size >= sizeof(godot::Color)) {
        std::memcpy(&r_out, p_part.raw_base_ptr + offset, sizeof(godot::Color));
    } else {
        godot::Vector3 v;
        std::memcpy(&v, p_part.raw_base_ptr + offset, sizeof(godot::Vector3));
        r_out = godot::Color(v.x, v.y, v.z, 1.0f);
    }
    return true;
}

[[nodiscard]] inline bool read_u32_or_bool_elem(
    const GrantPartPOD &p_part,
    int64_t p_idx,
    uint32_t &r_out
) noexcept {
    if (!p_part.raw_base_ptr || p_idx < 0) {
        return false;
    }
    const uint32_t stride = std::max<uint32_t>(1u, p_part.element_stride);
    const size_t offset = static_cast<size_t>(p_idx) * static_cast<size_t>(stride);
    if (stride >= sizeof(uint32_t) && offset + sizeof(uint32_t) <= p_part.capacity_bytes) {
        std::memcpy(&r_out, p_part.raw_base_ptr + offset, sizeof(uint32_t));
        return true;
    }
    if (offset + 1u <= p_part.capacity_bytes) {
        r_out = static_cast<uint32_t>(p_part.raw_base_ptr[offset]);
        return true;
    }
    return false;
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

} // namespace ideam::core::lighting::detail
