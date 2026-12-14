#pragma once

/**
 * @file cinematography_task_helpers.h
 * @brief Shared DRY grant-resolution, bounds-checked buffer readers/writers, selection mutation,
 *        and UI property helpers for `ideam_presentation/core/cinematography/` task logics.
 *
 * Intentionally NOT named `*_logic.h` so `scripts/generate_registries.py` does not
 * scan it as a task logic header.
 */

#include "core/cinematography/cinematography_common.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace ideam::core::cinematography::detail {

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

template <typename T_Vec>
[[nodiscard]] inline bool read_vec_elem(
    const GrantPartPOD &p_part,
    int64_t p_idx,
    T_Vec &r_out
) noexcept {
    if (!p_part.raw_base_ptr || p_idx < 0) {
        return false;
    }
    const uint32_t stride = std::max<uint32_t>(sizeof(T_Vec), p_part.element_stride);
    const size_t offset = static_cast<size_t>(p_idx) * static_cast<size_t>(stride);
    if (offset + sizeof(T_Vec) > p_part.capacity_bytes) {
        return false;
    }
    std::memcpy(&r_out, p_part.raw_base_ptr + offset, sizeof(T_Vec));
    return true;
}

template <typename T_Vec>
[[nodiscard]] inline bool write_vec_elem(
    const GrantPartPOD &p_part,
    int64_t p_idx,
    const T_Vec &p_val
) noexcept {
    if (!p_part.raw_base_ptr || p_idx < 0) {
        return false;
    }
    const uint32_t stride = std::max<uint32_t>(sizeof(T_Vec), p_part.element_stride);
    const size_t offset = static_cast<size_t>(p_idx) * static_cast<size_t>(stride);
    if (offset + sizeof(T_Vec) > p_part.capacity_bytes) {
        return false;
    }
    std::memcpy(p_part.raw_base_ptr + offset, &p_val, sizeof(T_Vec));
    return true;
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

} // namespace ideam::core::cinematography::detail
